#pragma once

#include "Filters.h"
#include "Tube.h"
#include <array>

/** The bass side: four amps from clean to dirty and the two preamp pedals in front of them.
    Knobs are all 0..10 and each step changes the sound by a small, even amount. */
namespace vnd
{
enum BassModel { crystal, picker, growl, gritSmash, numBassModels };
enum BassValve { bassValveStock, v6550, vKT88, vBass6L6, bassValveOff };

struct BassSettings
{
    double gain = 5, blend = 5, bass = 5, loMid = 5, hiMid = 5, treble = 5, drive = 5, master = 5;
    double darkOn = 0, darkLevel = 5, darkBlend = 6, darkDrive = 4, darkLow = 5, darkLoMid = 5, darkHiMid = 5, darkTreble = 5,
           darkAttack = 1, darkGrunt = 1;                                // switches: 0 cut, 1 flat, 2 boost
    double preOn = 0, prePre = 4, preBuzz = 5, prePunch = 5, preCrunch = 5, preDrive = 4, preLow = 5, preHigh = 5, preLevel = 5;

    static constexpr int count = 27;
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
        ampSplit.reset(); darkSplit.reset(); preSplit.reset();
        for (auto* f : { &deep, &soft, &dirtPre, &dirtVoice, &dirtTop, &eqLow, &eqLoMid, &eqHiMid, &eqTreble,
                         &valveLow, &valveMid, &valveHigh, &gruntHp, &attackShelf, &darkTop, &darkLow, &darkLoMid, &darkHiMid, &darkTreble,
                         &preBuzz, &prePunch, &preCrunch, &preScoop, &preTop, &preLow, &preHigh })
            f->reset();
        for (auto& d : dc) d.reset();
        power.reset();
    }

    void update(int newModel, int newValve, const BassSettings& s)
    {
        struct Voice
        {
            int stages;
            double minDb, maxDb;                   // dirt, spread evenly over the DRIVE knob
            double tightHz;                        // lows that go round the dirt
            double preHz, preQ, preDb, voiceHz, voiceDb, topHz, dirtDb, trimDb;
        };
        static const Voice voices[numBassModels]
        {
            { 1, -14,  10,  90, 2000, 0.7, 1.0,   70,  1.5,  7000, 0.0,   0.0 },     // Crystal Clarity
            { 2,  -4,  24, 130, 1500, 0.8, 4.0,  900,  2.5,  4500, 0.0,   0.0 },     // Picker
            { 2,   4,  32, 110,  650, 0.9, 6.0,  500,  4.0,  3400, 0.0,   0.0 },     // Growl
            { 3,  36,  72, 140,  900, 0.6, 5.0,  350, -2.0,  4000, 7.0, -11.0 },     // Grit N Smash
        };
        model = std::clamp(newModel, 0, (int) numBassModels - 1);
        valve = newValve;
        const auto& v = voices[model];
        const auto step = [](double knob) { return knob - 5.0; };

        inputGain = dbToGain(2.4 * step(s.gain));
        blend = s.blend / 10.0;
        ampSplit.set(fs, v.tightHz);
        deep.lowShelf(fs, 90, 3.5);             // a bass amp is built for the bottom,
        soft.highShelf(fs, 2600, -5.0);         // and does not sizzle like a guitar amp
        stages = v.stages;
        dirtPre.peak(fs, v.preHz, v.preQ, v.preDb);
        const double total = v.minDb + (v.maxDb - v.minDb) * s.drive / 10.0;
        for (int i = 0; i < 3; ++i) { clip[i].set(total / v.stages, i == 1 ? 0.3 : 0.12); dc[i].setCutoff(fs, 25); }
        dirtVoice.peak(fs, v.voiceHz, 0.8, v.voiceDb);
        dirtTop.lowPass(fs, v.topHz, 0.7);
        dirtLevel = dbToGain(v.dirtDb);
        trim = dbToGain(v.trimDb);

        eqLow.lowShelf(fs, 80, 2.2 * step(s.bass));
        eqLoMid.peak(fs, 350, 0.8, 2.2 * step(s.loMid));
        eqHiMid.peak(fs, 1500, 0.8, 2.2 * step(s.hiMid));
        eqTreble.highShelf(fs, 4000, 2.2 * step(s.treble));

        power.set(fs, -11.0 + 1.6 * step(s.master), 0.08, 5, 5, 60);
        masterGain = dbToGain(2.0 * step(s.master));
        valveLow.lowShelf(fs, 90, valve == vKT88 ? 1.8 : 0.0);
        valveMid.peak(fs, 500, 0.7, valve == vBass6L6 ? -2.5 : 0.0);
        valveHigh.highShelf(fs, 3000, valve == vBass6L6 ? 2.5 : valve == vKT88 ? 1.2 : 0.0);

        // DARK V: blend, level, drive, the two voicing switches and a four band EQ
        darkMix = s.darkOn;
        darkSplit.set(fs, 130);
        gruntHp.highPass(fs, interpolate(s.darkGrunt, 420, 250, 90), 0.6);
        attackShelf.highShelf(fs, 2800, interpolate(s.darkAttack, -9, 0, 9));
        darkClipA.set(4.0 + 2.0 * s.darkDrive, 0.1);
        darkClipB.set(1.4 * s.darkDrive, 0.0);
        darkTop.lowPass(fs, 5000, 0.7);
        darkBlend = s.darkBlend / 10.0;
        darkLow.lowShelf(fs, 100, 2.4 * step(s.darkLow));
        darkLoMid.peak(fs, 500, 0.9, 2.4 * step(s.darkLoMid));
        darkHiMid.peak(fs, 2800, 0.9, 2.4 * step(s.darkHiMid));
        darkTreble.highShelf(fs, 5000, 2.4 * step(s.darkTreble));
        darkLevel = dbToGain(2.4 * step(s.darkLevel));

        // V-AMP 1000: the tube amp in a rack box
        preMix = s.preOn;
        preSplit.set(fs, 130);
        preInput = dbToGain(2.4 * (s.prePre - 4.0));
        preBuzz.lowShelf(fs, 110, 2.0 * step(s.preBuzz));
        prePunch.peak(fs, 800, 0.7, 2.4 * step(s.prePunch));
        preCrunch.peak(fs, 2600, 0.7, 2.4 * step(s.preCrunch));
        preClip.set(-6.0 + 3.0 * s.preDrive, 0.35);
        preScoop.peak(fs, 500, 0.6, -3.0);
        preTop.lowPass(fs, 5000, 0.7);
        preLow.lowShelf(fs, 80, 2.4 * step(s.preLow));
        preHigh.highShelf(fs, 3500, 2.4 * step(s.preHigh));
        preLevel = dbToGain(2.4 * step(s.preLevel));
    }

    inline double process(double x)
    {
        if (darkMix > 0.0) x += darkMix * (darkPedal(x) - x);
        if (preMix > 0.0)  x += preMix * (preamp(x) - x);
        x *= inputGain;

        // The lows stay clean and firm, the dirt works above them; BLEND brings the two together
        const double low = ampSplit.low(x), high = ampSplit.high(x);
        double d = dirtPre.process(high);
        for (int i = 0; i < stages; ++i) d = dc[i].high(clip[i].process(d));
        d = ampSplit.clean(dirtTop.process(dirtVoice.process(d)));
        double y = low + (1.0 - blend) * high + blend * dirtLevel * d;

        y = eqTreble.process(eqHiMid.process(eqLoMid.process(eqLow.process(y))));
        if (valve != bassValveOff)
        {
            if (valve == vKT88)         y = power.process(y, [](double v) { const double w = 0.85 * v; return w / std::sqrt(std::sqrt(1.0 + w * w * w * w)); }) * 1.1;
            else if (valve == vBass6L6) y = power.process(y, [](double v) { return 0.9 * std::tanh(1.25 * v + 0.12) - 0.9 * std::tanh(0.12); });
            else                        y = power.process(y);
            y = valveHigh.process(valveMid.process(valveLow.process(y)));
        }
        return soft.process(deep.process(y)) * masterGain * trim * 1.5;       // level with the guitar side
    }

private:
    static double interpolate(double position, double a, double b, double c)
    {
        return position < 1.0 ? a + (b - a) * position : b + (c - b) * (position - 1.0);
    }

    inline double darkPedal(double x)
    {
        const double low = darkSplit.low(x), high = darkSplit.high(x);
        double d = attackShelf.process(gruntHp.process(high));
        d = darkSplit.clean(darkTop.process(darkClipB.process(darkClipA.process(d))));
        const double y = low + (1.0 - darkBlend) * high + darkBlend * d;
        return darkTreble.process(darkHiMid.process(darkLoMid.process(darkLow.process(y)))) * darkLevel;
    }

    inline double preamp(double x)
    {
        x = preBuzz.process(x);
        const double low = preSplit.low(x);
        double d = preCrunch.process(prePunch.process(preSplit.high(x) * preInput));
        d = preSplit.clean(preTop.process(preScoop.process(preClip.process(d))));
        return preHigh.process(preLow.process(low + d)) * preLevel;
    }

    double fs = 48000;
    int model = 0, valve = bassValveStock, stages = 1;
    BassClip clip[3], darkClipA, darkClipB, preClip;
    OnePole dc[3];
    PowerAmp power;
    BassSplit ampSplit, darkSplit, preSplit;
    Biquad deep, soft, dirtPre, dirtVoice, dirtTop, eqLow, eqLoMid, eqHiMid, eqTreble,
           valveLow, valveMid, valveHigh, gruntHp, attackShelf, darkTop, darkLow, darkLoMid, darkHiMid, darkTreble,
           preBuzz, prePunch, preCrunch, preScoop, preTop, preLow, preHigh;
    double inputGain = 1, blend = 0.5, masterGain = 1, trim = 1, dirtLevel = 1;
    double darkMix = 0, darkBlend = 0.6, darkLevel = 1, preMix = 0, preInput = 1, preLevel = 1;
};
}
