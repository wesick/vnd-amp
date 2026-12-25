#pragma once

#include "Filters.h"

namespace vnd
{
/** Smooth studio-style compressor for the clean guitar. */
class Compressor
{
public:
    void prepare(double sampleRate) { fs = sampleRate; env = 0; reductionDb = 0; }

    void set(double amount, double attackMs, double levelDb)
    {
        // A gentle one: a soft knee, a low ratio (at most 3 to 1) and a slow let-go, so that the pick still speaks
        threshold = -16.0 - 0.20 * amount;
        slope = 1.0 - 1.0 / (1.3 + amount * 0.018);
        attack = 1.0 - std::exp(-1.0 / (0.001 * attackMs * fs));
        release = 1.0 - std::exp(-1.0 / (0.220 * fs));
        makeup = dbToGain(levelDb + 0.07 * amount);
    }

    /** Gain to apply to a sample. */
    inline double gainFor(double x)
    {
        const double level = std::abs(x);
        env = std::max(level, env * 0.9992);
        const double over = gainToDb(env) - threshold;
        const double knee = over < -8 ? 0 : over > 8 ? over : (over + 8) * (over + 8) / 32.0;
        const double wanted = knee * slope;
        reductionDb += (wanted > reductionDb ? attack : release) * (wanted - reductionDb);
        return std::pow(10.0, -reductionDb / 20.0) * makeup;
    }

private:
    double fs = 48000, env = 0, reductionDb = 0, threshold = -20, slope = 0.5, attack = 0, release = 0, makeup = 1;
};

/** Green overdrive: the clipping sits in the feedback loop, so the clean guitar is
    always underneath, and lows below 720 Hz are hardly driven. In front of a high
    gain amp (low drive, high level) it is what makes chugs tight. */
class Overdrive
{
public:
    void set(double fs, double drive, double tone, double level)
    {
        const double pot = 51e3 + 500e3 * std::pow(drive / 10.0, 1.6);
        gain = pot / 4700.0;
        input.setCutoff(fs, 720);
        feedback.setCutoff(fs, std::min(1.0 / (2 * pi * pot * 51e-12), 20000.0));
        body.setCutoff(fs, 16);
        toneLow.setCutoff(fs, 723);
        bright = 0.10 + 0.62 * tone / 10.0;
        out = dbToGain(-20 + 32 * std::pow(level / 10.0, 0.75));
    }

    void reset() { input.reset(); feedback.reset(); body.reset(); toneLow.reset(); }

    inline double process(double volts)
    {
        const double driven = feedback.low(input.high(volts) * gain);
        const double clipped = 0.33 * std::asinh(driven / 0.25) / std::sqrt(1.0 + 0.012 * driven * driven / (1.0 + 0.012 * driven * driven));
        const double y = body.high(volts + clipped);
        const double low = toneLow.low(y);
        return (low + bright * (y - low)) * out;
    }

private:
    OnePole input, feedback, body, toneLow;
    double gain = 10, bright = 0.4, out = 1;
};

/** Four distortion pedals in one box. */
class Distortion
{
public:
    enum Type { metal, vintage, modern, muff };

    void set(double fs, int newType, double drive, double tone, double mid, double level)
    {
        type = newType;
        const double d = drive / 10.0;
        out = dbToGain(-26 + 30 * std::pow(level / 10.0, 0.8));
        const double midDb = (mid - 5) * 2.6, toneDb = (tone - 5) * 2.2;

        if (type == metal)
        {
            // The metal pedals of the nineties: lows leave before the clipping, so strings do not
            // smear each other, and come back afterwards as one firm bump. Two stages, diodes last
            gain1 = dbToGain(8 + 30 * d); gain2 = dbToGain(11);
            tight.highPass(fs, 150 + 60 * d, 0.80); push.peak(fs, 850, 0.45, 6);
            hp1.setCutoff(fs, 60); hp2.setCutoff(fs, 160);
            lp1.setCutoff(fs, 4200); lp2.setCutoff(fs, 6500);
            shape.peak(fs, 750, 0.7, 1.0 + midDb);
            low.peak(fs, 104, 1.35, 9.5); high.highShelf(fs, 2300, -4.0 + toneDb);
            boxy.peak(fs, 270, 0.9, -4.0); fizz.lowPass(fs, 5000, 0.72);
        }
        else if (type == muff)        // big muff family: two clipping stages, scooped, thick
        {
            gain1 = dbToGain(10 + 24 * d); gain2 = dbToGain(16);
            hp1.setCutoff(fs, 95); hp2.setCutoff(fs, 110);
            lp1.setCutoff(fs, 3200); lp2.setCutoff(fs, 4200);
            shape.peak(fs, 850, 0.6, -5 + midDb);
            low.lowShelf(fs, 130, 3); high.highShelf(fs, 2600, 2 + toneDb);
        }
        else if (type == vintage)     // single op-amp and hard diodes, round top
        {
            gain1 = dbToGain(8 + 42 * d); gain2 = 1;
            hp1.setCutoff(fs, 60 + 260 * d); hp2.setCutoff(fs, 30);
            lp1.setCutoff(fs, 9000 - 5200 * d); lp2.setCutoff(fs, 1800 * std::pow(5.0, tone / 10.0));
            shape.peak(fs, 700, 0.6, 1.5 + midDb);
            low.lowShelf(fs, 120, 0); high.highShelf(fs, 3000, 0);
        }
        else                          // tight, focused, for low tunings
        {
            gain1 = dbToGain(8 + 22 * d); gain2 = dbToGain(12);
            hp1.setCutoff(fs, 420); hp2.setCutoff(fs, 160);
            lp1.setCutoff(fs, 6000); lp2.setCutoff(fs, 6500);
            shape.peak(fs, 1100, 0.7, 2 + midDb);
            low.lowShelf(fs, 110, 5); high.highShelf(fs, 3200, toneDb);
        }
    }

    void reset()
    {
        for (auto* f : { &hp1, &hp2, &lp1, &lp2 }) f->reset();
        for (auto* f : { &shape, &low, &high, &tight, &push, &boxy, &fizz }) f->reset();
    }

    inline double process(double volts)
    {
        if (type == metal)
        {
            double y = push.process(tight.process(hp1.high(volts))) * gain1;
            y = lp1.low(std::tanh(y + 0.18) - 0.178);                                    // soft, a little uneven
            y = hp2.high(y) * gain2;
            y = 0.74 * y / std::sqrt(std::sqrt(1.0 + y * y * y * y));                    // diodes to ground
            y = fizz.process(boxy.process(shape.process(lp2.low(y))));
            return high.process(low.process(y)) * out;
        }
        double x = hp1.high(volts) * gain1;
        if (type == vintage)
        {
            x = lp1.low(x);
            x = 0.7 * x / std::pow(1.0 + std::pow(std::abs(x), 5.0), 0.2);
        }
        else
        {
            x = lp1.low(std::tanh(x));
            x = hp2.high(x) * gain2;
            x = type == muff ? std::tanh(x) : 0.55 * std::asinh(1.6 * std::tanh(x + 0.12) - 0.19);
        }
        return high.process(low.process(shape.process(lp2.low(x)))) * out;
    }

private:
    int type = 0;
    OnePole hp1, hp2, lp1, lp2;
    Biquad shape, low, high, tight, push, boxy, fizz;
    double gain1 = 1, gain2 = 1, out = 1;
};
}
