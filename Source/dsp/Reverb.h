#pragma once

#include "Filters.h"
#include <vector>

namespace vnd
{
/** Stereo room: early reflections plus an eight line feedback network. The lows are
    kept out of it, so a big hall does not cloud the guitar. */
class RoomReverb
{
public:
    enum Type { studio, chamber, plate, hall, arena, numTypes };

    void prepare(double sampleRate)
    {
        fs = sampleRate;
        for (auto& l : lines) l.assign((size_t) (0.16 * fs) + 8, 0.0f);
        pre.assign((size_t) (0.25 * fs) + 8, 0.0f);
        for (auto& d : diffusers) d.buffer.assign((size_t) (0.02 * fs) + 8, 0.0f);
        type = -1;
        clear();
    }

    void clear()
    {
        for (auto& l : lines) std::fill(l.begin(), l.end(), 0.0f);
        std::fill(pre.begin(), pre.end(), 0.0f);
        for (auto& d : diffusers) { std::fill(d.buffer.begin(), d.buffer.end(), 0.0f); d.pos = 0; }
        for (auto& d : damp) d.reset();
        lowCut.reset(); highCut.reset(); write = preWrite = 0; phase = 0;
    }

    /** decay 0..10 stretches the natural length of the chosen space. */
    void set(int newType, double decay)
    {
        struct Space { double size, seconds, preMs, dampHz, early; };
        static const Space spaces[numTypes]
        {
            { 0.30, 0.45,  4, 7000, 1.00 },   // studio room
            { 0.50, 0.95, 10, 6200, 0.70 },   // chamber
            { 0.42, 1.50,  2, 9000, 0.00 },   // plate
            { 0.85, 2.30, 24, 4800, 0.45 },   // hall
            { 1.00, 3.80, 42, 3800, 0.35 },   // arena
        };
        newType = std::clamp(newType, 0, (int) numTypes - 1);
        if (newType == type && std::abs(decay - lastDecay) < 1.0e-3) return;
        if (newType != type) { type = newType; clear(); }
        lastDecay = decay;

        const auto& s = spaces[type];
        const double seconds = s.seconds * std::pow(2.2, (decay - 5) / 5.0);
        static const double ms[8] { 43.1, 53.7, 61.9, 71.3, 83.3, 97.1, 109.7, 127.3 };
        for (int i = 0; i < 8; ++i)
        {
            length[i] = std::max(8, (int) (ms[i] * s.size * 0.001 * fs));
            feedback[i] = std::pow(10.0, -3.0 * length[i] / fs / seconds);
            damp[i].setCutoff(fs, s.dampHz);
        }
        static const double diffuse[4] { 4.77, 3.59, 12.73, 9.31 };
        for (int i = 0; i < 4; ++i) diffusers[i].length = std::max(4, (int) (diffuse[i] * (0.5 + 0.5 * s.size) * 0.001 * fs));
        preLength = std::max(1, (int) (s.preMs * 0.001 * fs));
        early = s.early;
        lowCut.highPass(fs, 170, 0.707);
        highCut.lowPass(fs, std::min(s.dampHz * 1.4, 9500.0), 0.707);
        level = 0.55 / std::sqrt(std::max(0.4, seconds));
        sizeMs = 34.0 * s.size;
    }

    inline void process(double in, double& left, double& right)
    {
        pre[(size_t) preWrite] = (float) highCut.process(lowCut.process(in));
        const auto tap = [this](double samples)
        {
            int p = preWrite - (int) samples;
            if (p < 0) p += (int) pre.size();
            return (double) pre[(size_t) p];
        };
        const double e = sizeMs * 0.001 * fs;
        const double earlyL = tap(preLength + 0.21 * e) + 0.8 * tap(preLength + 0.47 * e) - 0.6 * tap(preLength + 0.83 * e) + 0.45 * tap(preLength + 1.31 * e);
        const double earlyR = tap(preLength + 0.29 * e) - 0.8 * tap(preLength + 0.59 * e) + 0.6 * tap(preLength + 0.71 * e) + 0.45 * tap(preLength + 1.47 * e);
        double x = tap(preLength);
        if (++preWrite >= (int) pre.size()) preWrite = 0;

        for (auto& d : diffusers) x = d.process(x);

        double v[8], sum = 0;
        phase += 0.9 / fs;
        if (phase >= 1) phase -= 1;
        const double wobble = (phase < 0.5 ? phase : 1 - phase) * 2 * 0.00035 * fs;   // keeps the tail from ringing metallic
        for (int i = 0; i < 8; ++i)
        {
            const double back = length[i] - 1 - ((i & 1) ? wobble : 0.00035 * fs - wobble) * (length[i] > 200 ? 1.0 : 0.0);
            const int whole = (int) back;
            const double f = back - whole;
            const int size = (int) lines[i].size();
            int a = write - whole; if (a < 0) a += size;
            int b = a - 1;         if (b < 0) b += size;
            v[i] = damp[i].low((1 - f) * lines[i][(size_t) a] + f * lines[i][(size_t) b]) * feedback[i];
            sum += v[i];
        }
        for (int i = 0; i < 8; ++i)
            lines[i][(size_t) write] = (float) (v[i] - 0.25 * sum + ((i & 2) ? -x : x) * 0.5);
        if (++write >= (int) lines[0].size()) write = 0;

        left = level * (v[0] - v[2] + v[4] - v[6] + 0.4 * early * earlyL);
        right = level * (v[1] - v[3] + v[5] - v[7] + 0.4 * early * earlyR);
    }

private:
    struct AllPass
    {
        std::vector<float> buffer;
        int length = 4, pos = 0;
        inline double process(double x)
        {
            const double d = buffer[(size_t) pos], in = x + 0.6 * d;
            buffer[(size_t) pos] = (float) in;
            if (++pos >= length) pos = 0;
            return d - 0.6 * in;
        }
    };

    double fs = 48000, lastDecay = -1, early = 0, level = 0.5, phase = 0, sizeMs = 10, feedback[8] {};
    int type = -1, write = 0, preWrite = 0, preLength = 1, length[8] {};
    std::vector<float> lines[8], pre;
    AllPass diffusers[4];
    OnePole damp[8];
    Biquad lowCut, highCut;
};
}
