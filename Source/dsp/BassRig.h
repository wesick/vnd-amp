#pragma once

#include "Filters.h"
#include "Tube.h"
#include <array>

/** The bass side: four amps and the two preamp pedals in front of them.
    Knobs are all 0..10 and each step changes the sound by a small, even amount. */
namespace vnd
{
/** violet: our own, a clean and a dirty voice (ideas borrowed from a Laney Richter preamp).
    surgeon: after the 1972 Ampeg SVT preamp drawing. muddy: after an Orange AD200B preamp tracing.
    grave: for black and death metal, after the Gallien-Krueger 800RB preamp (hi boost, mid contour) with a
    dirt stage of our own that leaves the bottom clean.
    Tone controls are filters set to the ranges of those circuits, not a part by part model. */
enum BassModel { violet, surgeon, muddy, grave, numBassModels };
enum BassValve { bassValveStock, v6550, vKT88, vBass6L6, bassValveOff };

struct BassSettings
{
    double gain = 5, clean = 5, bass = 5, loMid = 5, mid = 5, hiMid = 5, treble = 5, presence = 5, master = 5,
           midFreq = 1,                                                  // 220, 800, 3000 Hz
           dirty = 1, ultraHi = 0, ultraLo = 0, bassCut = 0, power = 1;  // switches
    double drvOn = 0, drvDrive = 4, drvBlend = 5, drvTone = 5, drvLevel = 5;      // the DRIVE pedal

    static constexpr int count = 20;
    double* begin() { return &gain; }
    const double* begin() const { return &gain; }

    bool closeTo(const BassSettings& o) const
    {
        for (int i = 0; i < count; ++i) if (std::abs(begin()[i] - o.begin()[i]) > 1.0e-4) return false;
        return true;
    }

    void moveTowards(const BassSettings& t, double k)
    {
        for (int i = 0; i < count; ++i)
        {
            double& a = begin()[i];
            const double b = t.begin()[i];
            a += k * (b - a);
            if (std::abs(b - a) < 1.0e-4) a = b;
        }
    }
};
static_assert(sizeof(BassSettings) == BassSettings::count * sizeof(double), "every setting must be smoothed");

/** A soft clipper that keeps a signal of the usual size at the same level however hard it is driven,
    so a drive knob changes the colour and not the volume. */
struct BassClip
{
    double gain = 1, bias = 0, offset = 0, scale = 1;

    void set(double gainDb, double newBias)
    {
        constexpr double usual = 0.25;
        gain = dbToGain(gainDb);
        bias = newBias;
        offset = std::tanh(bias);
        scale = usual / std::max(0.5 * (std::tanh(gain * usual + bias) - std::tanh(-gain * usual + bias)), 1.0e-6);
    }

    inline double process(double x) const { return (std::tanh(gain * x + bias) - offset) * scale; }
};

/** Splits off the bottom of the bass so that it never goes through the dirt: however much drive
    is dialled in, the low notes stay as they were. The same filter again takes out what the
    clipping itself makes down there. */
struct BassSplit
{
    Biquad l1, l2, h1, h2, c1, c2;

    void set(double fs, double f)
    {
        l1.lowPass(fs, f, 0.7071); l2.lowPass(fs, f, 0.7071);
        h1.highPass(fs, f, 0.7071); h2.highPass(fs, f, 0.7071);
        c1.highPass(fs, f, 0.7071); c2.highPass(fs, f, 0.7071);
    }
    void reset() { for (auto* b : { &l1, &l2, &h1, &h2, &c1, &c2 }) b->reset(); }
    inline double low(double x)   { return l2.process(l1.process(x)); }
    inline double high(double x)  { return h2.process(h1.process(x)); }
    inline double clean(double x) { return c2.process(c1.process(x)); }
};

class BassChannel
{
public:
    void prepare(double sampleRate) { fs = sampleRate; reset(); }

    void reset()
    {
        ampSplit.reset(); drvSplit.reset();
        for (auto* f : { &deep, &soft, &dirtPre, &dirtVoice, &dirtTop, &eqLow, &eqLoMid, &eqHiMid, &eqTreble, &eqPresence, &eqSwitchA, &eqSwitchB, &eqSwitchC, &mud, &snap,
                         &valveLow, &valveMid, &valveHigh, &drvTop })
            f->reset();
        for (auto& d : dc) d.reset();
        power.reset();
    }

    void update(int newModel, int newValve, const BassSettings& s)
    {
        model = std::clamp(newModel, 0, (int) numBassModels - 1);
        valve = newValve;
        const auto step = [](double knob) { return knob - 5.0; };
        ampOn = s.power;
        dirty = model == violet || model == grave ? s.dirty : 1.0;
        const double nothing = 0.0;
        double presenceDb = nothing, clarity = 0.0;
        inputGain = 1.0;
        deep.lowShelf(fs, 90, 3.5);             // a bass amp is built for the bottom,
        soft.highShelf(fs, 2600, -5.0);         // and does not sizzle like a guitar amp

        if (model == violet)
        {
            // GAIN is the dirt, CLEAN is the clarity: how much clean attack stays, and how open it is
            clarity = step(s.clean);
            ampSplit.set(fs, 110);
            stages = 2;
            dirtPre.peak(fs, 900, 0.7, 4.0);
            const double total = 2.0 + 4.4 * s.gain;
            for (int i = 0; i < 3; ++i) { clip[i].set(total / stages, i == 1 ? 0.3 : 0.12); dc[i].setCutoff(fs, 25); }
            dirtVoice.peak(fs, 500, 0.8, 2.0);
            dirtTop.lowPass(fs, 4800, 0.7);
            cleanShare = s.clean / 10.0;
            soft.highShelf(fs, 3500, -2.0);
            eqLow.lowShelf(fs, 90, 2.4 * step(s.bass));
            eqLoMid.peak(fs, 350, 0.8, 2.4 * step(s.loMid));
            eqHiMid.peak(fs, 1200, 0.8, 2.4 * step(s.hiMid));
            eqTreble.highShelf(fs, 4000, 2.4 * step(s.treble));
            presenceDb = 2.0 * step(s.presence);
            eqSwitchA.peak(fs, 500, 0.6, -2.5);              // the gentle scoop of the clean voice
            eqSwitchB.peak(fs, 1000, 0.7, 0.0); eqSwitchC.peak(fs, 1000, 0.7, 0.0);
            trim = dbToGain(1.0);
        }
        else if (model == grave)
        {
            ampSplit.set(fs, 120);
            stages = 3;
            dirtPre.peak(fs, 900, 0.5, 7.0);                 // the dirt bites on the upper middle
            const double total = 24.0 + 4.8 * s.gain;
            for (int i = 0; i < 3; ++i) { clip[i].set(total / stages, i == 1 ? 0.35 : 0.1); dc[i].setCutoff(fs, 60); }
            dirtVoice.peak(fs, 2200, 0.8, 4.0);
            dirtTop.lowPass(fs, 6500, 0.7);
            cleanShare = 0.0;
            soft.highShelf(fs, 5000, -3.0);
            eqLow.lowShelf(fs, 80, 2.4 * step(s.bass));
            eqLoMid.peak(fs, 500, 0.8, 2.4 * step(s.mid));
            eqHiMid.peak(fs, 500, 1.2, -4.0);                // the 800RB's mid contour
            eqTreble.highShelf(fs, 3000, 2.4 * step(s.treble));
            presenceDb = 2.0 * step(s.presence);
            eqSwitchA.highShelf(fs, 1500, 3.0);              // and its hi boost
            eqSwitchB.peak(fs, 1000, 0.7, 0.0); eqSwitchC.peak(fs, 1000, 0.7, 0.0);
            trim = dbToGain(-7.0);
        }
        else
        {
            const bool svt = model == surgeon;
            ampSplit.set(fs, svt ? 70 : 90);
            stages = 2;
            dirtPre.peak(fs, svt ? 700 : 1100, 0.6, svt ? 2.0 : 3.0);
            const double total = svt ? -12.0 + 3.6 * s.gain : -8.0 + 4.2 * s.gain;
            for (int i = 0; i < 3; ++i) { clip[i].set(total / stages, i == 1 ? 0.35 : 0.2); dc[i].setCutoff(fs, 20); }
            dirtVoice.peak(fs, 500, 0.8, 0.0);
            dirtTop.lowPass(fs, svt ? 6500 : 7500, 0.7);
            cleanShare = 0.0;
            eqLow.lowShelf(fs, svt ? 80 : 100, 2.4 * step(s.bass));
            eqTreble.highShelf(fs, svt ? 4000 : 3000, 2.4 * step(s.treble));
            eqHiMid.peak(fs, 1000, 0.7, 0.0);
            if (svt)
            {
                // Mid range: up to 10 dB up and 20 dB down, at the frequency the switch picks
                const double f = std::exp(interpolate(s.midFreq, std::log(220.0), std::log(800.0), std::log(3000.0)));
                eqLoMid.peak(fs, f, 0.9, (s.mid > 5 ? 2.0 : 4.0) * step(s.mid));
                eqSwitchA.lowShelf(fs, 70, 6.0 * s.ultraLo);  // ULTRA LO: more bottom, less middle
                eqSwitchB.peak(fs, 500, 0.6, -8.0 * s.ultraLo);
                eqSwitchC.highShelf(fs, 5000, 9.0 * s.ultraHi);
                mud.lowShelf(fs, 140, -10.0 * s.bassCut);     // BASS CUT
                trim = dbToGain(5.5);
            }
            else
            {
                eqLoMid.peak(fs, 550, 0.6, 2.2 * step(s.mid));
                eqSwitchA.peak(fs, 1000, 0.7, 0.0); eqSwitchB.peak(fs, 1000, 0.7, 0.0); eqSwitchC.peak(fs, 1000, 0.7, 0.0);
                soft.highShelf(fs, 3200, -3.0);
                trim = dbToGain(4.0);
            }
        }
        if (model != surgeon) mud.peak(fs, 300, 0.9, -1.4 * clarity);
        snap.peak(fs, 2500, 0.8, 1.8 * clarity);
        eqPresence.peak(fs, 5000, 0.7, presenceDb);
        dirtLevel = dbToGain(0.0);

        power.set(fs, -11.0 + 1.6 * step(s.master), 0.08, 5, 5, 60);
        masterGain = dbToGain(2.0 * step(s.master));
        valveLow.lowShelf(fs, 90, valve == vKT88 ? 1.8 : 0.0);
        valveMid.peak(fs, 500, 0.7, valve == vBass6L6 ? -2.5 : 0.0);
        valveHigh.highShelf(fs, 3000, valve == vBass6L6 ? 2.5 : valve == vKT88 ? 1.2 : 0.0);

        // DRIVE pedal: a loose break-up above 250 Hz. The bottom goes round it, so it cannot turn to mud
        drvMix = s.drvOn;
        drvSplit.set(fs, 250);
        drvClip.set(-2.0 + 2.2 * s.drvDrive, 0.18);
        drvTop.lowPass(fs, 1200.0 * std::pow(6.0, s.drvTone / 10.0), 0.6);
        drvBlend = s.drvBlend / 10.0;
        drvLevel = dbToGain(2.4 * step(s.drvLevel));
    }

    inline double process(double x)
    {
        if (drvMix > 0.0) x += drvMix * (drive(x) - x);
        x *= inputGain;

        if (ampOn <= 0.0) return x;
        const double in = x;
        x *= inputGain;

        // The lows stay clean and firm, the dirt works above them
        const double low = ampSplit.low(x), high = ampSplit.high(x);
        double d = dirtPre.process(high);
        for (int i = 0; i < stages; ++i) d = dc[i].high(clip[i].process(d));
        d = ampSplit.clean(dirtTop.process(dirtVoice.process(d)));
        double y = low + d;
        if (model == violet)
        {
            const double open = high, grit = low + cleanShare * open + d;
            y = (low + open) + dirty * (grit - (low + open));
        }
        else if (model == grave)
            y = (low + high) + dirty * (y - (low + high));
        y = snap.process(mud.process(y));
        y = eqPresence.process(eqTreble.process(eqHiMid.process(eqLoMid.process(eqLow.process(y)))));
        y = eqSwitchC.process(eqSwitchB.process(eqSwitchA.process(y)));
        if (valve != bassValveOff)
        {
            if (valve == vKT88)         y = power.process(y, [](double v) { const double w = 0.85 * v; return w / std::sqrt(std::sqrt(1.0 + w * w * w * w)); }) * 1.1;
            else if (valve == vBass6L6) y = power.process(y, [](double v) { return 0.9 * std::tanh(1.25 * v + 0.12) - 0.9 * std::tanh(0.12); });
            else                        y = power.process(y);
            y = valveHigh.process(valveMid.process(valveLow.process(y)));
        }
        y = soft.process(deep.process(y)) * masterGain * trim * 1.5;       // level with the guitar side
        return in + ampOn * (y - in);
    }

private:
    static double interpolate(double position, double a, double b, double c)
    {
        return position < 1.0 ? a + (b - a) * position : b + (c - b) * (position - 1.0);
    }

    inline double drive(double x)
    {
        const double low = drvSplit.low(x), high = drvSplit.high(x);
        const double dirt = drvSplit.clean(drvTop.process(drvClip.process(high)));
        return (low + (1.0 - drvBlend) * high + drvBlend * dirt) * drvLevel;
    }

    double fs = 48000;
    int model = 0, valve = bassValveStock, stages = 1;
    BassClip clip[3], drvClip;
    OnePole dc[3];
    PowerAmp power;
    BassSplit ampSplit, drvSplit;
    Biquad deep, soft, dirtPre, dirtVoice, dirtTop, eqLow, eqLoMid, eqHiMid, eqTreble,
           valveLow, valveMid, valveHigh, drvTop,
           eqPresence, eqSwitchA, eqSwitchB, eqSwitchC, mud, snap;
    double inputGain = 1, cleanShare = 0.5, dirty = 1, ampOn = 1, masterGain = 1, trim = 1, dirtLevel = 1;
    double drvMix = 0, drvBlend = 0.5, drvLevel = 1;
};
}
