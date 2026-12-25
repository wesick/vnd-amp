#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <cmath>
#include <vector>

namespace vnd
{
/** The delay pedal. Every repeat loses some top and some low end, so the echoes sit behind the playing
    instead of piling up on it. A change of time glides, the way a tape echo does. */
class EchoDelay
{
public:
    static constexpr double longest = 1.0;       // seconds

    void prepare(double sampleRate)
    {
        fs = sampleRate;
        line.assign((size_t) (longest * fs) + 8, 0.0f);
        glide = 1.0 - std::exp(-1.0 / (0.12 * fs));
        dark = 1.0 - std::exp(-2.0 * juce::MathConstants<double>::pi * 3800.0 / fs);
        thin = 1.0 - std::exp(-2.0 * juce::MathConstants<double>::pi * 140.0 / fs);
        clear();
    }

    void clear()
    {
        std::fill(line.begin(), line.end(), 0.0f);
        low = body = 0; write = 0; now = 0;
    }

    /** milliseconds, and the FEEDBACK knob from 0 to 10. */
    void set(double milliseconds, double knob)
    {
        target = juce::jlimit(0.02, longest, milliseconds * 0.001) * fs;
        feedback = juce::jlimit(0.0, 10.0, knob) * 0.085;
        if (now <= 0) now = target;
    }

    /** Takes what is played and returns only the echo. */
    double process(double in)
    {
        now += glide * (target - now);
        const int size = (int) line.size();
        double at = (double) write - now;
        if (at < 0) at += size;
        const int i = (int) at;
        const double f = at - i;
        const double echo = line[(size_t) i] * (1.0 - f) + line[(size_t) ((i + 1) % size)] * f;
        low += dark * (echo - low);
        body += thin * (low - body);
        const double heard = low - body;
        line[(size_t) write] = (float) (in + std::tanh(heard * feedback));
        write = (write + 1) % size;
        return heard;
    }

private:
    std::vector<float> line;
    double fs = 48000, now = 0, target = 0, feedback = 0, glide = 0, dark = 0, thin = 0, low = 0, body = 0;
    int write = 0;
};
}
