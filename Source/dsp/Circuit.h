#pragma once

#include "Tube.h"

namespace vnd
{
/** The V series: amplifiers written down as circuits. Every stage has the resistors
    and capacitors of its real counterpart; the filters follow from those values.
    Sources: Robinette (SLO-100, JCM800, AB763), ampbooks.com (SLO), common schematics. */
struct Filter1
{
    double b0 = 1, b1 = 0, a1 = 0, z = 0;
    void reset() { z = 0; }
    /** (n0 + n1 s) / (d0 + d1 s) */
    void set(double fs, double n0, double n1, double d0, double d1)
    {
        const double c = 2 * fs, a = d0 + d1 * c;
        b0 = (n0 + n1 * c) / a; b1 = (n0 - n1 * c) / a; a1 = (d0 - d1 * c) / a;
    }
    inline double process(double x) { const double y = b0 * x + z; z = b1 * x - a1 * y; return y; }
};

struct Filter3
{
    double B[4] { 1, 0, 0, 0 }, A[4] { 1, 0, 0, 0 }, z[3] {};
    void reset() { z[0] = z[1] = z[2] = 0; }
    /** Polynomials in s, lowest power first. */
    void set(double fs, const double (&n)[4], const double (&d)[4])
    {
        static const double shape[4][4] { { 1, 3, 3, 1 }, { 1, 1, -1, -1 }, { 1, -1, -1, 1 }, { 1, -3, 3, -1 } };
        double b[4] {}, a[4] {}, c = 1;
        for (int k = 0; k < 4; ++k, c *= 2 * fs)
            for (int i = 0; i < 4; ++i) { b[i] += n[k] * c * shape[k][i]; a[i] += d[k] * c * shape[k][i]; }
        for (int i = 0; i < 4; ++i) { B[i] = b[i] / a[0]; A[i] = a[i] / a[0]; }
    }
    inline double process(double x)
    {
        const double y = B[0] * x + z[0];
        z[0] = B[1] * x - A[1] * y + z[1];
        z[1] = B[2] * x - A[2] * y + z[2];
        z[2] = B[3] * x - A[3] * y;
        return y;
    }
};

//==============================================================================
/** Phase inverter and push-pull pair, solved from the Koren pentode equations along the
    load line. Scaled so that the small signal gain and the clipping level are both 1:
    what is left is the character of the valve, i.e. how it gets from one to the other. */
class PowerCurve
{
public:
    struct Pentode { double mu, ex, kg1, kp, kvb, supply, screen, bias, loadPerSide; };

    explicit PowerCurve(const Pentode& t)
    {
        const auto current = [&t](double plate, double grid)
        {
            const double e = t.screen / t.kp * std::log1p(std::exp(std::min(300.0, t.kp * (1.0 / t.mu + grid / t.screen))));
            return 2.0 * std::pow(e, t.ex) / t.kg1 * std::atan(std::max(0.0, plate) / t.kvb);
        };
        const auto drive = [&t](double swing)
        {
            // The inverter runs out of volts, then the grid conducts and holds the peak
            const double g = t.bias + 95.0 * std::tanh(swing / 95.0), over = g / 1.2;
            return g - (over > 40 ? g : 1.2 * std::log1p(std::exp(over))) * 0.92;
        };
        const auto output = [&](double swing)
        {
            const double push = drive(swing), pull = drive(-swing);
            double lo = -t.supply, hi = t.supply;
            for (int k = 0; k < 50; ++k)
            {
                const double v = 0.5 * (lo + hi);
                ((current(t.supply - v, push) - current(t.supply + v, pull)) * t.loadPerSide > v ? lo : hi) = v;
            }
            return 0.5 * (lo + hi);
        };
        const double slope = (output(0.5) - output(-0.5)), top = output(400.0), scale = top / slope;
        for (int i = 0; i <= size; ++i) table[(size_t) i] = output((lowest + i * step) * scale) / top;
    }

    /** Value and slope. */
    inline double operator()(double x, double& slope) const
    {
        const double p = std::clamp((x - lowest) / step, 1.0, (double) size - 2.0);
        const int i = (int) p; const double f = p - i;
        const double a = table[(size_t) i - 1], b = table[(size_t) i], c = table[(size_t) i + 1], d = table[(size_t) i + 2];
        const double k1 = c - a, k2 = 2 * a - 5 * b + 4 * c - d, k3 = 3 * (b - c) + d - a;
        slope = 0.5 * (k1 + f * (2 * k2 + 3 * f * k3)) / step;
        return b + 0.5 * f * (k1 + f * (k2 + f * k3));
    }
    inline double operator()(double x) const { double s; return (*this)(x, s); }

private:
    static constexpr int size = 2048;
    static constexpr double lowest = -8.0, step = 16.0 / size;
    std::array<double, size + 1> table {};
};

enum Valve { valveOff = -1, valveStock = 0, EL34, V6L6, EL84 };

/** Koren parameters. They land within about 13 % of the data sheet currents at the usual
    250 V operating points: 100 mA (EL34), 72 mA (6L6GC), 48 mA (EL84). */
inline const PowerCurve& getPowerCurve(int valve)
{
    //                                   mu     ex    kg1    kp   kvb  supply screen bias  load
    static const PowerCurve el34 ({ 11.0,  1.35,  650,  60,  24,  460, 400, -34,  850 });
    static const PowerCurve sixl6({  8.7,  1.35, 1460,  48,  12,  460, 440, -46, 1050 });
    static const PowerCurve el84 ({ 21.3,  1.24,  402, 111,  18,  330, 310, -10.5, 2000 });
    return valve == EL34 ? el34 : valve == EL84 ? el84 : sixl6;
}

/** Small bottles run out of power first: the same signal pushes them further. */
inline double valvePush(int valve) { return valve == EL84 ? 1.75 : valve == EL34 ? 1.15 : 1.0; }

/** What each valve family adds around its curve: output transformers and screens are not neutral. */
struct ValveVoice
{
    Biquad low, mid, high;
    void reset() { low.reset(); mid.reset(); high.reset(); }
    void set(double fs, int valve)
    {
        // First the plain amplifier: without output valves the speaker loses its bloom at both ends
        const double v[4][5] { { -3.0, 550, 2.6, -3.0, 0.45 }, { 0.0, 1150, 1.8, 0.4, 0.55 }, { 1.4, 620, -1.4, 1.0, 0.60 }, { -1.8, 2700, 2.2, 0.8, 0.50 } };
        const auto& t = v[valve <= valveStock ? 0 : std::min(valve, 3)];
        low.lowShelf(fs, 95, t[0]); mid.peak(fs, t[1], t[4], t[2]); high.highShelf(fs, 4200, t[3]);
    }
    inline double process(double x) { return high.process(mid.process(low.process(x))); }
};

/** Output stage inside its real feedback loop. The loop flattens the speaker while there is
    headroom and lets go when the valves clip; presence and depth open it in the highs and lows. */
class FeedbackPower
{
public:
    struct Spec { int valve; double feedbackDb, sag, resonanceHz, resonanceDb, riseDb; };

    void set(double fs, const Spec& s, int valve, double presence, double depth)
    {
        solid = valve == valveOff;
        const int v = valve <= valveStock ? s.valve : valve;
        curve = &getPowerCurve(v);
        voice.set(fs, v);
        push = valvePush(v) / valvePush(s.valve);
        makeup = std::pow(push, -0.6);
        loop = dbToGain(s.feedbackDb) - 1.0;
        sag = s.sag * (v == EL84 ? 1.25 : 1.0);
        sagUp = 1.0 - std::exp(-1.0 / (0.010 * fs));
        sagDown = 1.0 - std::exp(-1.0 / (0.120 * fs));
        speakerLow.peak(fs, s.resonanceHz, 1.2, s.resonanceDb);
        speakerHigh.highShelf(fs, 3200, s.riseDb);
        openHigh.highShelf(fs, 1500, -1.6 * presence);
        openLow.lowShelf(fs, 120, -1.6 * depth);
        // What the loop cannot reach on its own, so that both knobs work on every amp
        air.highShelf(fs, 2600, (presence - 5) * (0.70 - 0.03 * s.feedbackDb));
        lowEnd.lowShelf(fs, 85, (depth - 5) * (0.95 - 0.04 * s.feedbackDb));
        transformerLow.setCutoff(fs, 28); transformerHigh.setCutoff(fs, 15000);
    }

    void reset()
    {
        for (auto* f : { &speakerLow, &speakerHigh, &openHigh, &openLow, &air, &lowEnd }) f->reset();
        voice.reset(); transformerLow.reset(); transformerHigh.reset(); supply = 0; last = 0;
    }

    inline double process(double x)
    {
        double y;
        if (solid)
            y = 1.35 * x / std::pow(1.0 + std::pow(std::abs(x) / 1.6, 6.0), 1.0 / 6.0);     // plain amplifier: flat, stiff, no colour
        else
        {
            x *= push;
            const double load = std::min(std::abs(x), 1.4);
            supply += (load > supply ? sagUp : sagDown) * (load - supply);
            const double rail = 1.0 - sag * supply;

            // speaker = zs + zd * tube(e), feedback = bs + bd * speaker, e = drive - loop * feedback
            const double zd = speakerLow.b0 * speakerHigh.b0, zs = speakerHigh.b0 * speakerLow.z1 + speakerHigh.z1;
            const double bd = openHigh.b0 * openLow.b0, bs = openLow.b0 * openHigh.z1 + openLow.z1;
            const double target = x * (1.0 + loop) - loop * (bs + bd * zs), k = loop * bd * zd;
            double e = last, tube = 0;
            for (int i = 0; i < 8; ++i)
            {
                double slope; tube = rail * (*curve)(e / rail, slope);
                const double move = (e + k * tube - target) / (1.0 + k * std::max(0.0, slope));
                e -= move;
                if (std::abs(move) < 1.0e-7) break;
            }
            last = std::clamp(e, -50.0, 50.0);
            tube = rail * (*curve)(e / rail);
            y = speakerHigh.process(speakerLow.process(tube));
            openLow.process(openHigh.process(y));
            y = voice.process(y) * makeup;
        }
        return lowEnd.process(air.process(transformerHigh.low(transformerLow.high(y))));
    }

private:
    const PowerCurve* curve = nullptr;
    ValveVoice voice;
    Biquad speakerLow, speakerHigh, openHigh, openLow, air, lowEnd;
    OnePole transformerLow, transformerHigh;
    double push = 1, makeup = 1, loop = 0, sag = 0, sagUp = 0, sagDown = 0, supply = 0, last = 0;
    bool solid = false;
};

//==============================================================================
struct Circuit
{
    static constexpr double k = 1e3, M = 1e6, u = 1e-6, n = 1e-9, p = 1e-12;

    struct Triode { double supply, plateR, cathodeR, cathodeC, plateC; };        // cathodeC 0: not bypassed
    /** Coupling cap, series resistor with its treble cap, resistor to ground. */
    struct Network { double couplingC, seriesR, seriesC, groundR; };

    int numStages;
    Triode stage[5];
    Network after[4];
    double bright;               // cap across the gain pot, which is after[0].groundR (or after the tone stack)
    bool stackFirst;             // American clean: tone stack and volume right after the first valve
    bool follower;               // cathode follower drives the tone stack
    ToneStack::Parts stack;
    double boostDb;              // treble booster in front, part of the classic British crunch rig
    FeedbackPower::Spec power;
    double powerDb;              // from volts after the tone stack to the output stage, MASTER at 4
    double trimDb;
    double potRange;             // how gently GAIN comes up: the ratio between full and the lowest usable setting
    double edgeDb, midDb;        // where these amps are usually dialled in, with TREBLE and MID still at 5
};

enum { firstCircuit = 7, numCircuits = 6 };

inline const Circuit& getCircuit(int index)
{
    constexpr double k = Circuit::k, M = Circuit::M, u = Circuit::u, n = Circuit::n, p = Circuit::p;
    static const Circuit circuits[numCircuits]
    {
        // CLEAN: American black panel, two 12 inch, 6L6. Heavy feedback, enormous headroom
        { 3, { { 400, 100*k, 1.5*k, 25*u, 0 }, { 400, 100*k, 1.5*k, 25*u, 0 }, { 400, 100*k, 820, 25*u, 0 } },
          { {}, { 22*n, 3.3*M, 10*p, 220*k } }, 120*p, true, false,
          { 250*k, 250*k, 10*k, 100*k, 250*p, 100*n, 47*n }, 0,
          { V6L6, 14, 0.05, 88, 6, 5 }, -45, -13, 25, -6, 3 },

        // VRUNCH: British early seventies, EL34, a treble booster kicking the front end
        { 3, { { 340, 100*k, 2.7*k, 0.68*u, 0 }, { 340, 100*k, 820, 0.68*u, 0 }, { 340, 100*k, 820, 0, 0 } },
          { { 22*n, 470*k, 500*p, 1*M }, { 22*n, 470*k, 470*p, 150*k } }, 250*p, false, true,
          { 250*k, 1*M, 25*k, 33*k, 500*p, 22*n, 22*n }, 3.5,
          { EL34, 6, 0.14, 102, 6, 5 }, -37.5, -15, 100, -5, 4 },

        // VARSHAL: British 800, cold clipper of 10k, EL34, light feedback
        { 3, { { 300, 100*k, 2.7*k, 0.68*u, 0 }, { 300, 100*k, 10*k, 0, 0 }, { 300, 100*k, 820, 0, 0 } },
          { { 22*n, 470*k, 470*p, 1*M }, { 22*n, 470*k, 470*p, 470*k } }, 1*n, false, true,
          { 220*k, 1*M, 22*k, 33*k, 470*p, 22*n, 22*n }, 0,
          { EL34, 7, 0.12, 104, 6, 5 }, -36, -14.3, 100, -5, 3 },

        // VEAVY: American high gain with one valve more than the rest, very cold third stage, 6L6
        { 5, { { 350, 220*k, 1.8*k, 1*u, 0 }, { 350, 100*k, 1.5*k, 0.68*u, 0 }, { 350, 100*k, 39*k, 0, 220*p },
               { 350, 100*k, 1.5*k, 1*u, 0 }, { 350, 100*k, 1.5*k, 0, 0 } },
          { { 22*n, 470*k, 470*p, 1*M }, { 22*n, 470*k, 100*p, 470*k }, { 22*n, 220*k, 0, 330*k }, { 22*n, 1*M, 22*p, 68*k } }, 220*p, false, true,
          { 250*k, 1*M, 25*k, 47*k, 500*p, 22*n, 22*n }, 0,
          { V6L6, 10, 0.07, 98, 7, 6 }, -38, -14, 600, -6, 4 },

        // VESA: American dual channel, modern mode: no feedback, valve rectifier, big and loose
        { 4, { { 360, 220*k, 1.8*k, 1*u, 0 }, { 360, 100*k, 1.8*k, 1*u, 0 }, { 360, 100*k, 39*k, 0, 680*p }, { 360, 220*k, 1.8*k, 1*u, 0 } },
          { { 22*n, 680*k, 500*p, 250*k }, { 22*n, 470*k, 0, 1*M }, { 22*n, 220*k, 0, 330*k } }, 180*p, false, true,
          { 250*k, 250*k, 25*k, 47*k, 680*p, 22*n, 22*n }, 0,
          { V6L6, 0.5, 0.20, 86, 7, 6 }, -38, -12.5, 400, -3.5, 2.5 },

        // VOLDANO: the super lead overdrive, 39k cold clipper with 1 nF on its plate, strong feedback
        { 4, { { 360, 220*k, 1.8*k, 1*u, 0 }, { 350, 100*k, 1.8*k, 1*u, 0 }, { 350, 100*k, 39*k, 0, 1*n }, { 350, 220*k, 1.8*k, 1*u, 0 } },
          { { 22*n, 470*k, 2*n, 500*k }, { 22*n, 470*k, 0, 1*M }, { 22*n, 220*k, 0, 330*k } }, 1*n, false, true,
          { 250*k, 1*M, 25*k, 47*k, 470*p, 22*n, 22*n }, 0,
          { V6L6, 12, 0.09, 94, 6, 5 }, -39, -14.5, 400, -5, 4 },
    };
    return circuits[std::clamp(index, 0, numCircuits - 1)];
}

/** One valve with everything between the coupling cap and its plate: grid current through the
    resistance in front of it, load line, cut-off. Kept as an integral, so that the average over
    a sample step is exact: hard clipping without the digital roughness (antiderivative method). */
class StageCurve
{
public:
    StageCurve(const Circuit::Triode& t, double feedR)
    {
        const bool bypassed = t.cathodeC > 0;
        const double idle = TriodeCurve::solve(0, t.supply, t.plateR, t.cathodeR, 0), idleCathode = idle * t.cathodeR;
        const auto current = [&](double grid) { return bypassed ? TriodeCurve::solve(grid, t.supply, t.plateR, 0, idleCathode)
                                                                : TriodeCurve::solve(grid, t.supply, t.plateR, t.cathodeR, 0); };
        // The grid conducts once it passes the cathode. Without a bypass cap the cathode runs away from it
        limit = idleCathode;
        if (! bypassed)
        {
            double lo = 0, hi = t.supply;
            for (int k = 0; k < 40; ++k) { const double g = 0.5 * (lo + hi); (current(g) * t.cathodeR > g ? lo : hi) = g; }
            limit = lo;
        }
        const double pass = 2e3 / (2e3 + feedR);
        for (int i = 0; i < size; ++i)
        {
            const double u = lowest + i * step;
            value[(size_t) i] = (current(u - conducting(u) * (1 - pass)) - idle) * t.plateR;
        }
        for (int i = 1; i < size; ++i)      // integral of the cubic through each pair of points
            area[(size_t) i] = area[(size_t) i - 1] + step * (0.5 * (value[(size_t) i - 1] + value[(size_t) i]) + step * (slope(i - 1) - slope(i)) / 12.0);
        const double zero = integral(0);
        for (double& a : area) a -= zero;
    }

    /** Volts lost to grid current. */
    inline double conducting(double u) const
    {
        const double over = (u - limit) * 4.0;
        return over > 30 ? u - limit : over < -14 ? 0.0 : 0.25 * std::log1p(std::exp(over));
    }

    inline double at(double u) const
    {
        if (u <= lowest) return value[0];
        if (u >= highest) return value[(size_t) size - 1];
        const double p = (u - lowest) / step; const int i = std::min((int) p, size - 2); const double f = p - i;
        const double a = value[(size_t) i], b = value[(size_t) i + 1], da = step * slope(i), db = step * slope(i + 1);
        return a + f * (da + f * (3 * (b - a) - 2 * da - db + f * (2 * (a - b) + da + db)));
    }

    inline double integral(double u) const
    {
        if (u <= lowest) return area[0] + (u - lowest) * value[0];
        if (u >= highest) return area[(size_t) size - 1] + (u - highest) * value[(size_t) size - 1];
        const double p = (u - lowest) / step; const int i = std::min((int) p, size - 2); const double f = p - i;
        const double a = value[(size_t) i], b = value[(size_t) i + 1], da = step * slope(i), db = step * slope(i + 1);
        return area[(size_t) i] + step * f * (a + f * (da / 2 + f * ((3 * (b - a) - 2 * da - db) / 3 + f * (2 * (a - b) + da + db) / 4)));
    }

private:
    inline double slope(int i) const
    {
        return i <= 0 || i >= size - 1 ? 0.0 : (value[(size_t) i + 1] - value[(size_t) i - 1]) / (2 * step);
    }

    static constexpr int size = 2401;
    static constexpr double lowest = -20.0, step = 0.075, highest = lowest + step * (size - 1);
    std::array<double, size> value {}, area {};
    double limit = 1;
};

/** Source resistance of a stage: plate resistor beside the valve itself. */
inline double sourceR(const Circuit::Triode& t)
{
    const double inner = 65e3 + (t.cathodeC > 0 ? 0 : 101 * t.cathodeR);
    return t.plateR * inner / (t.plateR + inner);
}

/** The network in front of a stage, or null when there is only the grid stopper. */
inline const Circuit::Network* networkBefore(const Circuit& c, int stage)
{
    return stage > 0 && ! (c.stackFirst && stage == 1) ? &c.after[stage - 1] : nullptr;
}

inline double feedResistance(const Circuit& c, int stage)
{
    const auto* n = networkBefore(c, stage);
    return n == nullptr ? 34e3 : sourceR(c.stage[stage - 1]) + n->seriesR * n->groundR / (n->seriesR + n->groundR);
}

/** All valves of all amps, solved once. */
inline const StageCurve& getStageCurve(int circuit, int stage)
{
    static const std::vector<std::vector<StageCurve>> all = []
    {
        std::vector<std::vector<StageCurve>> v((size_t) numCircuits);
        for (int c = 0; c < numCircuits; ++c)
            for (int s = 0; s < getCircuit(c).numStages; ++s)
                v[(size_t) c].emplace_back(getCircuit(c).stage[s], feedResistance(getCircuit(c), s));
        return v;
    }();
    return all[(size_t) circuit][(size_t) stage];
}

class CircuitAmp
{
public:
    /** Not on the audio thread: solves the valves the first time. */
    static void warmUp() { getStageCurve(0, 0); for (int v : { EL34, V6L6, EL84 }) getPowerCurve(v); }

    void reset()
    {
        for (auto& s : stages) s.reset();
        stack.reset(); pot.reset(); booster.reset(); power.reset();
        for (auto* f : { &eqLow, &eqMid, &eqHigh }) f->reset();
    }

    void set(double fs, int index, int valve, double gainKnob, double bass, double mid, double treble, double presence, double depth, double master)
    {
        const auto& c = getCircuit(index);
        circuit = &c;
        for (int i = 0; i < c.numStages; ++i)
            stages[i].set(fs, c, i, getStageCurve(index, i));

        // Audio taper pot with its bright cap: the lower the setting, the more the highs slip past
        const double g = gainKnob / 10.0, potR = c.stackFirst ? 1.0e6 : c.after[0].groundR, turn = 0.0012 + 0.9988 * (std::pow(c.potRange, g) - 1.0) / (c.potRange - 1.0);
        const double upper = potR * (1.0 - turn) + 1.0, lower = potR * turn, stray = 60e-12;
        pot.set(fs, lower, lower * upper * c.bright, upper + lower, upper * lower * (c.bright + stray));

        const double taper = (std::pow(10.0, 1.2 * bass / 10.0) - 1.0) / (std::pow(10.0, 1.2) - 1.0);
        stack.set(fs, c.stack, 0.02 + 0.096 * treble, 0.02 + 0.096 * mid, 0.001 + 0.999 * taper);
        // The passive network alone moves little: these widen the reach of each knob, neutral at 5
        eqLow.lowShelf(fs, 130, (bass - 5) * 0.6);
        eqMid.peak(fs, 650, 0.45, (mid - 5) * 0.7 + c.midDb);
        eqHigh.highShelf(fs, 2200, (treble - 5) * 0.5 + c.edgeDb);
        booster.highShelf(fs, 700, c.boostDb);

        power.set(fs, c.power, valve, presence, depth);
        const double push = (master - 4) * 2.4;
        drive = dbToGain(c.powerDb + push);
        out = dbToGain(c.trimDb - 0.72 * push);
    }

    inline double process(double x)
    {
        if (circuit->boostDb > 0) x = booster.process(x);
        const int last = circuit->numStages - 1;
        for (int i = 0; i <= last; ++i)
        {
            x = stages[i].process(x);
            if (i == 0) x = pot.process(circuit->stackFirst ? stack.process(x) : x);
            if (i < last) x = -x;
        }
        // The follower's grid holds the plate back on its way up
        if (circuit->follower && x < 0) x /= std::sqrt(1.0 + x * x * (1.0 / (110.0 * 110.0)));
        if (! circuit->stackFirst) x = stack.process(x);
        x = eqHigh.process(eqMid.process(eqLow.process(x)));
        peakDrive = std::max(peakDrive, std::abs(x * drive));
        return power.process(x * drive) * out;
    }

    double peakDrive = 0;       // for the measurements in Tests.cpp

private:
    struct Stage
    {
        const StageCurve* curve = nullptr;
        Filter3 network; Filter1 cathode; OnePole plate;
        double bias = 0, charge = 0, discharge = 0, lastU = 0, lastF = 0;
        bool hasNetwork = false, hasCathode = false, hasPlate = false;

        void set(double fs, const Circuit& c, int index, const StageCurve& newCurve)
        {
            const auto& t = c.stage[index];
            const auto* net = networkBefore(c, index);
            if (curve != &newCurve) { curve = &newCurve; lastF = curve->integral(lastU); }
            hasNetwork = net != nullptr;
            const double feedR = feedResistance(c, index);
            double coupling = 22e-9, leak = 1e6;
            if (net != nullptr)
            {
                // Series and shunt impedances of the network, plus the input capacitance of the valve
                const double Rs = sourceR(c.stage[index - 1]), Cc = net->couplingC, R1 = net->seriesR, C1 = net->seriesC, R2 = net->groundR, C2 = 120e-12;
                const double t1 = R1 * C1, t2 = R2 * C2;
                const double num[4] { 0, Cc * R2, Cc * R2 * t1, 0 };
                const double den[4] { 1, Rs * Cc + t1 + t2 + Cc * (R1 + R2), Rs * Cc * (t1 + t2) + t1 * t2 + Cc * (R1 * t2 + R2 * t1), Rs * Cc * t1 * t2 };
                network.set(fs, num, den);
                coupling = Cc; leak = R1 + R2;
            }
            hasCathode = t.cathodeC > 0;
            if (hasCathode)
            {
                const double zero = 1.0 / (t.cathodeR * t.cathodeC), pole = zero * (1.0 + 101 * t.cathodeR / (65e3 + t.plateR));
                cathode.set(fs, zero, 1, pole, 1);
            }
            hasPlate = t.plateC > 0;
            if (hasPlate) plate.setCutoff(fs, 1.0 / (2 * pi * sourceR(t) * t.plateC));
            charge = 1.0 - std::exp(-1.0 / (std::max(0.0015, 0.35 * coupling * feedR) * fs));
            discharge = 1.0 - std::exp(-1.0 / (std::clamp(coupling * leak, 0.010, 0.030) * fs));
        }

        void reset() { network.reset(); cathode.reset(); plate.reset(); bias = lastU = 0; lastF = curve != nullptr ? curve->integral(0) : 0; }

        inline double process(double x)
        {
            if (hasNetwork) x = network.process(x);
            if (hasCathode) x = cathode.process(x);
            const double u = x - bias;
            if (hasNetwork)
            {
                const double wanted = std::min(curve->conducting(u) * 0.30, 4.0);
                bias += (wanted > bias ? charge : discharge) * (wanted - bias);
            }
            const double move = u - lastU, area = curve->integral(u);
            const double y = std::abs(move) > 1.0e-4 ? (area - lastF) / move : curve->at(0.5 * (u + lastU));
            lastU = u; lastF = area;
            return hasPlate ? plate.low(y) : y;
        }
    };

    const Circuit* circuit = &getCircuit(0);
    Stage stages[5];
    ToneStack stack;
    Filter1 pot;
    Biquad booster, eqLow, eqMid, eqHigh;
    FeedbackPower power;
    double drive = 1, out = 1;
};
}
