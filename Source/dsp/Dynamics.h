#pragma once

#include "Filters.h"

namespace vnd
{
/** Listens to the clean guitar and mutes the amp output, so the gate follows
    the playing and not the compressed, noisy distorted signal. */
class NoiseGate
{
public:
    void prepare(double sampleRate)
    {
        fs = sampleRate;
        hp.highPass(fs, 45, 0.707);
        envRelease = std::exp(-1.0 / (0.030 * fs));
        attack = 1.0 - std::exp(-1.0 / (0.0007 * fs));
        holdSamples = (int) (0.030 * fs);
        hp.reset(); env = 0; gain = 0; open = false; hold = 0;
    }

    void set(bool isOn, double thresholdDb, double releaseMs)
    {
        on = isOn;
        openLevel = dbToGain(thresholdDb);
        closeLevel = dbToGain(thresholdDb - 6.0);
        release = 1.0 - std::exp(-1.0 / (0.001 * releaseMs * fs / 3.0));
    }

    inline double next(double detector)
    {
        env = std::max(std::abs(hp.process(detector)), env * envRelease);
        if (env > openLevel)       { open = true; hold = holdSamples; }
        else if (env < closeLevel) { if (hold > 0) --hold; else open = false; }

        const double target = (open || ! on) ? 1.0 : 0.0;
        gain += (target > gain ? attack : release) * (target - gain);
        return gain;
    }

    bool isOpen() const { return open || ! on; }

private:
    double fs = 48000, env = 0, envRelease = 0, attack = 1, release = 0.001, openLevel = 0, closeLevel = 0, gain = 0;
    int hold = 0, holdSamples = 0;
    bool on = true, open = false;
    Biquad hp;
};

/** Dynamic wide (low Q) cut on the thump of palm mutes. It listens to the clean
    guitar and compares the lows with the rest: a palm mute is nearly all lows, a
    ringing chord is not, so open chords keep their body and only the build-up of
    the mutes is pulled down. The cut itself is made on the finished sound. */
class PalmControl
{
public:
    void prepare(double sampleRate)
    {
        fs = sampleRate;
        attack = coef(0.004); release = coef(0.070); average = coef(0.015); smooth = coef(0.003);
        detectLow.bandPass(fs, 120, 0.75);
        detectTop.highPass(fs, 500, 0.707);
        detectLow.reset(); detectTop.reset();
        for (auto& b : band) b.reset();
        lowPower = topPower = 0; reduction = 0; lastFreq = 0;
    }

    void set(bool isOn, double amountPercent, double freq, double thresholdDbToUse)
    {
        amount = isOn ? amountPercent / 100.0 : 0.0;
        thresholdDb = thresholdDbToUse;
        if (std::abs(freq - lastFreq) > 0.01)
        {
            lastFreq = freq;
            for (auto& b : band) b.bandPass(fs, freq, 0.75);
        }
    }

    /** Feed the clean guitar, returns how many dB to cut. */
    inline double detect(double x)
    {
        const double l = detectLow.process(x), t = detectTop.process(x);
        lowPower += (l * l > lowPower ? attack : release) * (l * l - lowPower);
        topPower += average * (t * t - topPower);

        // Below about -70 dBFS there is no playing, only noise
        const double ratioDb = lowPower > 1.0e-7 ? 10.0 * std::log10(lowPower / (topPower + 1.0e-9)) : -100.0;
        const double wanted = std::clamp((ratioDb - thresholdDb) * 1.2, 0.0, maxCutDb) * amount;
        reduction += smooth * (wanted - reduction);
        return reduction;
    }

    /** Cuts the band on one output channel. */
    inline double process(int channel, double x, double cutDb)
    {
        return x - (1.0 - std::pow(10.0, -cutDb / 20.0)) * band[channel].process(x);
    }

    static constexpr double maxCutDb = 12.0;

private:
    double coef(double seconds) const { return 1.0 - std::exp(-1.0 / (seconds * fs)); }

    double fs = 48000, attack = 0, release = 0, average = 0, smooth = 0;
    double lowPower = 0, topPower = 0, reduction = 0, amount = 0, thresholdDb = 0, lastFreq = 0;
    Biquad detectLow, detectTop, band[2];
};

/** Widening that vanishes completely in mono: what is added to the left is
    subtracted from the right. The lows are left in the centre. */
class Widener
{
public:
    void prepare(double sampleRate)
    {
        const double ms[4] { 11.3, 4.7, 3.1, 1.9 };
        for (int i = 0; i < 4; ++i)
        {
            length[i] = std::min((int) (ms[i] * 0.001 * sampleRate), maxDelay - 1);
            std::fill(std::begin(line[i]), std::end(line[i]), 0.0f);
            pos[i] = 0;
        }
        hp1.highPass(sampleRate, 280, 0.707);
        hp1.reset();
    }

    inline void process(double& left, double& right, double width)
    {
        double s = hp1.process(0.5 * (left + right));
        s = delay(0, s);
        for (int i = 1; i < 4; ++i)
        {
            const double delayed = line[i][pos[i]];
            const double in = s + 0.5 * delayed;
            s = delayed - 0.5 * in;
            line[i][pos[i]] = (float) in;
            if (++pos[i] >= length[i]) pos[i] = 0;
        }
        left += width * s;
        right -= width * s;
    }

private:
    inline double delay(int i, double x)
    {
        const double y = line[i][pos[i]];
        line[i][pos[i]] = (float) x;
        if (++pos[i] >= length[i]) pos[i] = 0;
        return y;
    }

    static constexpr int maxDelay = 4096;
    float line[4][maxDelay] {};
    int length[4] { 1, 1, 1, 1 }, pos[4] {};
    Biquad hp1;
};
}
