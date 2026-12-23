#pragma once

#include "Filters.h"
#include <array>
#include <vector>

namespace vnd
{
/** Transfer curve of a 12AX7 gain stage, solved once from the Koren tube equations
    and its load line. Input is grid voltage around the idle point, output is plate
    voltage around the idle point (sign flipped, so it does not invert). */
class TriodeCurve
{
public:
    TriodeCurve(double supply, double plateR, double cathodeR, bool cathodeBypassed)
    {
        const double idleCurrent = solve(0.0, supply, plateR, cathodeR, 0.0);
        const double idleCathode = idleCurrent * cathodeR;
        const double idlePlate = supply - idleCurrent * plateR;
        for (int i = 0; i < size; ++i)
        {
            const double grid = lowest + i * step;
            const double current = cathodeBypassed ? solve(grid, supply, plateR, 0.0, idleCathode)
                                                   : solve(grid, supply, plateR, cathodeR, 0.0);
            table[(size_t) i] = idlePlate - (supply - current * plateR);
        }
        headroom = idleCathode;
    }

    inline double operator()(double grid) const
    {
        const double p = std::clamp((grid - lowest) / step, 1.0, (double) size - 3.0);
        const int i = (int) p;
        const double f = p - i;
        // Cubic, so that the table itself adds no roughness
        const double a = table[(size_t) i - 1], b = table[(size_t) i], c = table[(size_t) i + 1], d = table[(size_t) i + 2];
        return b + 0.5 * f * (c - a + f * (2 * a - 5 * b + 4 * c - d + f * (3 * (b - c) + d - a)));
    }

    double gridHeadroom() const { return headroom; }   // volts above idle where the grid starts to conduct

    /** Current through the valve for a voltage on the grid, on its load line. */
    static double solve(double grid, double supply, double plateR, double cathodeR, double fixedCathode)
    {
        double lo = 0, hi = supply / plateR;
        for (int k = 0; k < 60; ++k)
        {
            const double i = 0.5 * (lo + hi), vk = fixedCathode + i * cathodeR;
            (plateCurrent(supply - i * plateR - vk, grid - vk) > i ? lo : hi) = i;
        }
        return 0.5 * (lo + hi);
    }

private:
    static double plateCurrent(double vp, double vg)
    {
        if (vp <= 0) return 0;
        const double e = vp / 600.0 * std::log1p(std::exp(600.0 * (0.01 + vg / std::sqrt(300.0 + vp * vp))));
        return 2.0 * std::pow(e, 1.4) / 1060.0;
    }

    static constexpr int size = 4096;
    static constexpr double lowest = -14.0, step = 26.0 / size;
    std::array<double, size> table {};
    double headroom = 1;
};

/** The three stage types high gain preamps are built from. */
inline const TriodeCurve& hotStage()   { static const TriodeCurve c(330, 220e3, 1.8e3, true);  return c; }
inline const TriodeCurve& warmStage()  { static const TriodeCurve c(330, 100e3, 1.5e3, true);  return c; }
inline const TriodeCurve& coldStage()  { static const TriodeCurve c(330, 100e3, 22e3, false);  return c; }

/** A triode with what makes it feel like one: the grid draws current when pushed,
    which rounds the peaks and slowly shifts the bias through the coupling cap, and
    the cathode bypass cap thins the lows before they can turn to mud. */
class TubeStage
{
public:
    struct Spec
    {
        const TriodeCurve& (*curve)();
        double couplingHz;      // coupling cap in front of the grid
        double cathodeHz;       // below this the stage has less gain
        double cathodeCutDb;    // how much less
        double millerHz;        // top end loss at the plate
        double sourceK;         // kOhm feeding the grid: higher rounds peaks more
    };

    void set(double fs, const Spec& s)
    {
        curve = &s.curve();
        limit = curve->gridHeadroom();
        coupling.setCutoff(fs, s.couplingHz);
        cathode.lowShelf(fs, s.cathodeHz, -s.cathodeCutDb);
        miller.setCutoff(fs, s.millerHz);
        squash = 2.0 / (2.0 + s.sourceK);
        charge = 1.0 - std::exp(-1.0 / (0.0025 * fs));
        discharge = 1.0 - std::exp(-1.0 / (0.022 * fs));
    }

    void reset() { coupling.reset(); cathode.reset(); miller.reset(); bias = 0; }

    inline double process(double volts)
    {
        double g = cathode.process(coupling.high(volts)) - bias;

        // Grid conduction: smooth knee, about 0.25 V wide
        const double over = (g - limit) * 4.0;
        const double conducting = over > 30 ? g - limit : 0.25 * std::log1p(std::exp(over));
        g -= conducting * (1.0 - squash);

        const double wanted = std::min(conducting * 0.35, 4.0);
        bias += (wanted > bias ? charge : discharge) * (wanted - bias);

        return miller.low((*curve)(g));
    }

private:
    const TriodeCurve* curve = nullptr;
    OnePole coupling, miller;
    Biquad cathode;
    double limit = 1, squash = 0, bias = 0, charge = 0, discharge = 0;
};

/** Push-pull output stage with a power supply that gives a little under load,
    an output transformer and the impedance of a real speaker. */
class PowerAmp
{
public:
    void set(double fs, double driveDb, double sagAmount, double depth, double presence, double resonanceHz)
    {
        drive = dbToGain(driveDb);
        sag = sagAmount;
        sagUp = 1.0 - std::exp(-1.0 / (0.012 * fs));
        sagDown = 1.0 - std::exp(-1.0 / (0.110 * fs));
        transformerLow.setCutoff(fs, 22);
        transformerHigh.setCutoff(fs, 17000);
        // The speaker asks for more at its resonance and in the highs, the knobs set how
        // much of that the feedback loop lets through
        resonance.peak(fs, resonanceHz, 1.1, 1.0 + 0.9 * depth);
        lowEnd.lowShelf(fs, 80, (depth - 5) * 0.55);
        air.highShelf(fs, 2400, -4.5 + 1.2 * presence);
        // Half of the level goes back, the rest is felt as "louder"
        makeup = dbToGain(-0.72 * driveDb);
    }

    void reset()
    {
        for (auto* f : { &resonance, &lowEnd, &air }) f->reset();
        transformerLow.reset(); transformerHigh.reset(); supply = 0;
    }

    inline double process(double x) { return process(x, [](double v) { return half(v) - half(-v); }); }

    /** With another output stage in place of the pair above. */
    template <typename Curve>
    inline double process(double x, Curve&& curve)
    {
        x *= drive;
        const double load = std::min(std::abs(x), 1.5);
        supply += (load > supply ? sagUp : sagDown) * (load - supply);
        const double rail = 1.0 - sag * supply;
        x = curve(x / rail);
        x = transformerHigh.low(transformerLow.high(x * rail)) * makeup;
        return air.process(lowEnd.process(resonance.process(x)));
    }

private:
    /** One side of the push-pull pair: idles slightly on, compresses into its limit. */
    static inline double half(double x)
    {
        const double on = x + 0.28;
        const double positive = 0.18 * (on > 5.0 ? on / 0.18 : std::log1p(std::exp(on / 0.18)));
        return positive / std::pow(1.0 + positive * positive * positive, 1.0 / 3.0);
    }

    double drive = 1, makeup = 1, sag = 0, sagUp = 0, sagDown = 0, supply = 0;
    OnePole transformerLow, transformerHigh;
    Biquad resonance, lowEnd, air;
};
}
