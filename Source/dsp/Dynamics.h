#pragma once

#include "Filters.h"

namespace vnd
{
/** How the gate suits an amp: how much sooner it closes than the knob says, and over how many dB the note fades.
    An amp that amplifies the hiss a lot closes sooner; a clean one lets the note ring to its end. */
struct GateFeel { double higherDb = 0, fadeDb = 7; };

/** Listens to the clean guitar and mutes the amp output, so the gate follows
    the playing and not the compressed, noisy distorted signal.
    It hears the strings and not the pickups: hum and hiss are left out of what it measures, and whatever
    steady noise remains is learned as the noise of this guitar, so a loud pickup cannot keep it open.
    A note that dies away is faded out, a string stopped by the hand is cut at once. */
class NoiseGate
{
public:
    void prepare(double sampleRate)
    {
        fs = sampleRate;
        holdSamples = (int) (0.018 * fs);
        blockSamples = (int) (0.5 * fs);
        attack = 1.0 - std::exp(-1.0 / (0.0007 * fs));
        rise = 1.0 - std::exp(-1.0 / (0.0015 * fs));
        fall = std::exp(-1.0 / (0.008 * fs));
        filters();
        for (auto* b : { &hp, &hp2, &lp }) b->reset();
        power = env = 0; hold = 0; gain = target = 0; opened = false; step = 0;
        sum = most = 0; counted = 0; before = -300; floorDb = -300;
        levels();
    }

    /** bass: its lows are the note itself, so they stay in what the gate hears. */
    void set(bool isOn, double newThresholdDb, double releaseMs, bool isBass = false, GateFeel feel = {})
    {
        on = isOn;
        release = 1.0 - std::exp(-1.0 / (0.001 * releaseMs * fs / 3.0));
        if (isBass != bass) { bass = isBass; filters(); floorDb = before = -300; }
        thresholdDb = newThresholdDb + feel.higherDb; fadeDb = feel.fadeDb;
        levels();
    }

    inline double next(double detector)
    {
        const double x = lp.process(hp2.process(hp.process(detector)));
        power += rise * (x * x - power);
        if (power >= env) { env = power; hold = holdSamples; }
        else if (hold > 0) --hold;
        else env = std::max(power, env * fall);

        learn();
        if (env > openPower * (opened && target < 0.9 ? 2.0 : 1.0)) { opened = true; target = 1; }
        else if (++step >= 16)
        {
            // Between the two levels the sound fades with the string, and does not come back up without a new note
            step = 0;
            const double t = opened ? (toDb(env) - closeDb) / (openDb - closeDb) : 0.0;
            if (t <= 0) { target = 0; opened = false; }
            else target = std::min(target, dbToGain(-50.0 * (1 - t) * (1 - t)));
        }
        const double wanted = on ? target : 1.0;
        gain += (wanted > gain && wanted == 1 ? attack : release) * (wanted - gain);
        return gain;
    }

    bool isOpen() const { return opened || ! on; }

private:
    static double toDb(double p) { return 10.0 * std::log10(p + 1e-30) + scaleDb; }

    void filters()
    {
        hp.highPass(fs, bass ? 28 : 90, 0.541); hp2.highPass(fs, bass ? 28 : 90, 1.307);
        lp.lowPass(fs, 2600, 0.707);
    }

    void levels()
    {
        // Never more than 24 dB away from what the knob says
        openDb = std::min(thresholdDb + 24.0, std::max(thresholdDb, floorDb + 7.0));
        closeDb = std::max(thresholdDb - fadeDb, std::min(openDb - 3.0, floorDb + 3.0));
        openPower = std::pow(10.0, (openDb - scaleDb) / 10.0);
    }

    /** Two halves of a second equally loud and with nothing standing out: nobody plays that evenly, it is the pickup.
        A string dies away by more than that however long it rings. */
    inline void learn()
    {
        sum += power; most = std::max(most, power);
        if (++counted < blockSamples) return;
        const double now = toDb(sum / counted), peak = toDb(most);
        if (now < -40.0 && std::abs(now - before) < 0.4 && peak - now < 9.0) { floorDb = now; levels(); }
        before = now; sum = most = 0; counted = 0;
    }

    static constexpr double scaleDb = 6.5;      // from mean power to what the knob calls the level of a note
    double fs = 48000, power = 0, env = 0, rise = 1, fall = 0, attack = 1, release = 0.001, gain = 0, target = 0;
    double thresholdDb = -62, fadeDb = 7, openDb = -62, closeDb = -69, openPower = 0, floorDb = -300, before = -300, sum = 0, most = 0;
    int hold = 0, holdSamples = 0, step = 0, counted = 0, blockSamples = 24000;
    bool on = true, opened = false, bass = false;
    Biquad hp, hp2, lp;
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
