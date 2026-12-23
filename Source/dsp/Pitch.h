#pragma once

#include "Filters.h"
#include <algorithm>
#include <atomic>
#include <complex>
#include <vector>

namespace vnd
{
/** The ringing part of a note, moved overtone by overtone, so there is nothing to splice.
    It looks at a tenth of a second at a time: far too slow for a pick stroke, ideal for a tail.
    It also forecasts the next moment from what it knows, and that tells when a note is
    steady enough to be handled here, and when something new has happened. */
class SteadyShift
{
public:
    void prepare(double sampleRate)
    {
        fs = sampleRate;
        n = 1024; while (n < 0.075 * fs) n *= 2;
        hop = n / 8;
        window.resize((size_t) n); turn.resize((size_t) n / 2); reverse.resize((size_t) n);
        int bits = 0; while ((1 << bits) < n) ++bits;
        for (int i = 0; i < n; ++i)
        {
            window[(size_t) i] = 0.5 - 0.5 * std::cos(2 * pi * i / n);
            int r = 0; for (int b = 0; b < bits; ++b) if (i & (1 << b)) r |= 1 << (bits - 1 - b);
            reverse[(size_t) i] = r;
        }
        for (int i = 0; i < n / 2; ++i) turn[(size_t) i] = std::polar(1.0, -2 * pi * i / n);
        for (auto* v : { &spectrum, &scratch }) v->assign((size_t) n, {});
        for (auto* v : { &angle, &lastAngle, &theta, &lastTheta, &power }) v->assign((size_t) n / 2 + 1, 0.0);
        peaks.reserve((size_t) n / 2);
        for (auto& z : out) z.assign((size_t) n * 4, 0.0);
        reset();
    }

    void reset() { frames = 0; running = false; u = 0; frameAt = 0; steady = false; calm = 0; lastCentre = 0; toForecast = 0; peaks.clear(); for (auto& z : out) std::fill(z.begin(), z.end(), 0.0); }

    bool ready() const { return running && frames > 9; }
    bool isSteady() const { return steady; }
    void stop() { running = false; calm = 0; }

    /** One sample forward. input(c, age) and shifted(age) give the past of the guitar and of the fast shifter. */
    template <typename In, typename Shifted> void advance(double ratio, const In& input, const Shifted& shifted, double* y)
    {
        ++now; u += ratio;
        if (++toForecast >= hop / 2) { toForecast = 0; forecast(input); }
        if (u >= frameAt) { analyse(ratio, input, shifted); frameAt += hop; }
        if (! ready()) return;
        const double at = u - 3;
        const auto i = (long long) std::floor(at); const double f = at - (double) i;
        for (int c = 0; c < 2; ++c)
        {
            const auto s = [&](int k) { return out[c][(size_t) ((i + k) & (4 * n - 1))]; };
            const double a = s(-1), m = s(0), e = s(1), g = s(2);
            y[c] = m + 0.5 * f * (e - a + f * (2 * a - 5 * m + 4 * e - g + f * (3 * (m - e) + g - a)));
        }
    }

private:
    struct Peak { int bin, from, to; double omega, size, phase; };

    void transform(std::vector<std::complex<double>>& a) const
    {
        for (int i = 0; i < n; ++i) if (const int j = reverse[(size_t) i]; i < j) std::swap(a[(size_t) i], a[(size_t) j]);
        for (int len = 2; len <= n; len *= 2)
            for (int i = 0, half = len / 2, step = n / len; i < n; i += len)
                for (int k = 0; k < half; ++k)
                {
                    auto& p = a[(size_t) (i + k)]; auto& q = a[(size_t) (i + k + half)]; const auto& w = turn[(size_t) (k * step)];
                    const double re = q.real() * w.real() - q.imag() * w.imag(), im = q.real() * w.imag() + q.imag() * w.real();
                    q = { p.real() - re, p.imag() - im }; p = { p.real() + re, p.imag() + im };
                }
    }

    static double wrap(double x) { return x - 2 * pi * std::round(x / (2 * pi)); }

    template <typename In, typename Shifted> void analyse(double ratio, const In& input, const Shifted& shifted)
    {
        // Both channels in one transform; time zero is the middle of the window
        for (int i = 0; i < n; ++i)
        {
            const double w = window[(size_t) i]; const int age = n - 1 - i;
            spectrum[(size_t) ((i + n / 2) & (n - 1))] = { w * input(0, age), w * input(1, age) };
        }
        transform(spectrum);
        const long long centre = now - (n - 1) + n / 2;
        const double span = (double) (centre - lastCentre); lastCentre = centre;
        std::swap(angle, lastAngle); std::swap(theta, lastTheta);
        double loudest = 0;
        for (int k = 0; k <= n / 2; ++k)
        {
            const auto a = spectrum[(size_t) k], b = std::conj(spectrum[(size_t) ((n - k) & (n - 1))]);
            const auto left = 0.5 * (a + b), right = std::complex<double>(0, -0.5) * (a - b), sum = left + right;     // mono decides, both follow
            angle[(size_t) k] = std::arg(sum); power[(size_t) k] = std::norm(sum); loudest = std::max(loudest, power[(size_t) k]);
        }
        peaks.clear();
        for (int k = 2; k < n / 2 - 2; ++k)
        {
            const double p = power[(size_t) k];
            if (p > loudest * 1e-10 && p > power[(size_t) k - 1] && p >= power[(size_t) k + 1] && p > power[(size_t) k - 2] && p >= power[(size_t) k + 2])
            {
                const double middle = 2 * pi * k / n;
                const double omega = middle + wrap(angle[(size_t) k] - lastAngle[(size_t) k] - middle * span) / span;
                const double off = std::clamp(omega * n / (2 * pi) - k, -0.9, 0.9);
                const double lobe = std::abs(off) < 1e-6 ? 1 : std::sin(pi * off) / (pi * off) / (1 - off * off);
                peaks.push_back({ k, k, k, omega, 4 * std::sqrt(p) / n / lobe, angle[(size_t) k] });
            }
        }
        if (peaks.empty()) { running = false; steady = false; calm = 0; return; }
        for (size_t i = 0; i < peaks.size(); ++i)           // each overtone owns the bins up to the valley
        {
            peaks[i].from = i == 0 ? 0 : peaks[i - 1].to + 1;
            if (i + 1 == peaks.size()) { peaks[i].to = n / 2; break; }
            int valley = peaks[i].bin; for (int k = peaks[i].bin; k < peaks[i + 1].bin; ++k) if (power[(size_t) k] < power[(size_t) valley]) valley = k;
            peaks[i].to = valley;
        }

        if (! running && steady && calm >= 4)
        {
            // Take over in phase with the fast shifter
            for (int i = 0; i < n; ++i) scratch[(size_t) ((i + n / 2) & (n - 1))] = window[(size_t) i] * shifted(n - 1 - i);
            transform(scratch);
            // from the middle of what was just looked at to the moment this frame is heard
            const double ahead = (n - 1) - n / 2 + (frameAt + n / 2 - (u - 3)) / ratio;
            for (auto& p : peaks)
            {
                const auto bin = (size_t) std::clamp((int) std::lround(p.omega * ratio * n / (2 * pi)), 1, n / 2 - 1);
                const double wanted = std::arg(scratch[bin]) + p.omega * ratio * ahead;
                for (int k = p.from; k <= p.to; ++k) theta[(size_t) k] = wrap(wanted - p.phase);
            }
            running = true; frames = 0;
            for (auto& z : out) std::fill(z.begin(), z.end(), 0.0);
        }
        else if (running)
            for (auto& p : peaks)
            {
                const auto b = (size_t) p.bin;
                const double turned = wrap(lastTheta[b] + lastAngle[b] + p.omega * hop - p.phase);
                for (int k = p.from; k <= p.to; ++k) theta[(size_t) k] = turned;
            }
        if (! running) return;

        ++frames;
        for (int k = 0; k <= n / 2; ++k)
        {
            const auto w = std::polar(1.0, theta[(size_t) k]);
            spectrum[(size_t) k] *= w;
            if (k > 0 && k < n / 2) spectrum[(size_t) (n - k)] *= std::conj(w);
        }
        for (auto& v : spectrum) v = std::conj(v);
        transform(spectrum);
        const auto start = (long long) std::llround(frameAt);
        for (int i = 0; i < n; ++i)
        {
            const auto v = spectrum[(size_t) ((i + n / 2) & (n - 1))]; const double w = window[(size_t) i] / (3.0 * n);
            const auto to = (size_t) ((start + i) & (4 * n - 1));
            if (i >= n - hop) out[0][to] = out[1][to] = 0;          // first visit of this frame
            out[0][to] += w * v.real(); out[1][to] -= w * v.imag();
        }
    }

    /** Does the guitar still do what its overtones said a moment ago? */
    template <typename In> void forecast(const In& input)
    {
        double wrong = 1e-14, all = 1e-14; const int points = std::min(hop / 4, mostPoints);
        std::fill(guess, guess + points, 0.0);
        const int found = std::min((int) peaks.size(), mostPoints), used = std::min(found, 32);
        for (int i = 0; i < found; ++i) order[i] = i;
        std::partial_sort(order, order + used, order + found, [this](int a, int b) { return peaks[(size_t) a].size > peaks[(size_t) b].size; });
        for (int j = 0; j < used; ++j)
        {
            const auto& p = peaks[(size_t) order[j]];
            const double first = p.phase + p.omega * (double) (now - 3 * (points - 1) - lastCentre);
            auto z = std::polar(p.size, first); const auto w = std::polar(1.0, 3 * p.omega);
            for (int i = 0; i < points; ++i) { guess[i] += z.real(); z *= w; }
        }
        for (int i = 0; i < points; ++i) { const int age = 3 * (points - 1 - i); const double x = input(0, age) + input(1, age); wrong += (x - guess[i]) * (x - guess[i]); all += x * x; }
        const double miss = wrong / all;
        steady = miss < (running ? 0.25 : 0.05) && ! peaks.empty();
        calm = steady ? calm + 1 : 0;
    }

    static constexpr int mostPoints = 512;
    double fs = 48000, u = 0, frameAt = 0, guess[mostPoints] {};
    int n = 4096, hop = 512, frames = 0, calm = 0, toForecast = 0, order[mostPoints] {};
    long long now = 0, lastCentre = 0;
    bool running = false, steady = false;
    std::vector<double> window, angle, lastAngle, theta, lastTheta, power, out[2];
    std::vector<int> reverse;
    std::vector<std::complex<double>> turn, spectrum, scratch;
    std::vector<Peak> peaks;
};

/** Live pitch shift for down/up tuning. A read head runs slower or faster than the
    write head and, before it has drifted too far, jumps by a whole number of string
    periods: the length is searched so that the waveforms line up. That is quick, and a new
    pick stroke brings the head straight back to it, so chugs stay as tight as they were
    played. But the overtones of a real string do not repeat exactly, and on a long note
    every jump would be heard as a wobble: once a note is steady, SteadyShift carries it. */
class PitchShifter
{
public:
    static constexpr double longestGuitar = 0.030, longestBass = 0.040;   // seconds a jump may cover

    void prepare(double sampleRate)
    {
        fs = sampleRate;
        size = 1; while (size < (int) (0.20 * fs)) size *= 2;
        for (auto* l : { &line[0], &line[1], &sum, &shifted, &heard }) l->assign((size_t) size, 0.0f);
        tail.prepare(fs);
        write = 0; mix = 0; fade = -1; semitones = 0; tailMix = 0; onTail = false; wait = 0;
        recent = older = block = middle = past = 0; blockCount = sinceStroke = 0;
        mixStep = 1.0 / (0.010 * fs);
        recentFall = std::exp(-1.0 / (0.004 * fs)); olderFall = std::exp(-1.0 / (0.060 * fs));
        restart();
    }

    void set(int newSemitones, bool bass)
    {
        longest = (bass ? longestBass : longestGuitar) * fs;
        if (newSemitones != 0 && newSemitones != semitones)
        {
            const bool wasUp = ratio > 1;
            ratio = std::pow(2.0, newSemitones / 12.0);
            if (semitones == 0 || wasUp != ratio > 1) restart();
            tail.stop(); onTail = false; tailMix = 0;
        }
        semitones = newSemitones;
    }

    /** Average delay, for the host. */
    static int latency(int semitones, bool bass, double sampleRate)
    {
        return semitones == 0 ? 0 : (int) (0.4 * (bass ? longestBass : longestGuitar) * sampleRate);
    }

    inline void process(double* x, int channels)
    {
        const int other = channels > 1 ? 1 : 0;
        line[0][(size_t) write] = (float) x[0]; line[1][(size_t) write] = (float) x[other];
        sum[(size_t) write] = (float) (x[0] + x[other]);
        const bool stroke = isStroke(std::abs(x[0] + x[other]));

        const double target = semitones != 0 ? 1.0 : 0.0;
        if (mix < target || mix > target) mix = target > mix ? std::min(1.0, mix + mixStep) : std::max(0.0, mix - mixStep);

        if (mix > 0)
        {
            delay += 1.0 - ratio; next += 1.0 - ratio;
            if (stroke) { toStroke(); onTail = false; tailStep = 1.0 / (0.003 * fs); }
            else if (fade < 0 && --wait <= 0) { wait = (int) (0.002 * fs); consider(); }

            double fast[2] {}, slow[2] {};
            const double f = fade * fade * (3 - 2 * fade);
            for (int c = 0; c < 2; ++c)
            {
                fast[c] = read(c, delay);
                if (fade >= 0) fast[c] += f * (read(c, next) - fast[c]);
            }
            if (fade >= 0 && (fade += fadeStep) >= 1) { delay = next; fade = -1; }

            shifted[(size_t) write] = (float) (fast[0] + fast[1]);
            tail.advance(ratio, [this](int c, int age) { return (double) line[c][(size_t) ((write - age) & (size - 1))]; },
                         [this](int age) { return (double) shifted[(size_t) ((write - age) & (size - 1))]; }, slow);
            if (! tail.isSteady()) { if (onTail) leaveTail(); else if (tailMix <= 0) tail.stop(); }
            else if (tail.ready() && tailMix <= 0) onTail = true;
            if (onTail) tailMix = std::min(1.0, tailMix + 1.0 / (0.040 * fs));
            else if (tailMix > 0 && (tailMix -= tailStep) <= 0) { tailMix = 0; tail.stop(); }

            const double g = tailMix * tailMix * (3 - 2 * tailMix);
            for (int c = 0; c < 2; ++c) fast[c] += g * (slow[c] - fast[c]);
            heard[(size_t) write] = (float) (fast[0] + fast[1]);
            for (int c = 0; c < channels; ++c) x[c] += mix * (fast[c] - x[c]);
        }
        else if (onTail || tailMix > 0) { tail.stop(); tailMix = 0; onTail = false; }
        write = (write + 1) & (size - 1);
    }

    /** How much of the sound comes from the seamless stage, 0..1. */
    double tailAmount() const { return tailMix; }

private:
    static constexpr double fadeTime = 0.012;
    double nearest() const { return 4 + (ratio > 1 ? fadeTime * fs * (ratio - 1) : 0); }
    void restart() { fade = -1; delay = next = nearest() + (ratio > 1 ? 0.3 * longest : 0); }

    /** Suddenly clearly louder than the last few periods of the string? */
    inline bool isStroke(double level)
    {
        recent = std::max(level, recent * recentFall);
        const bool stroke = recent > 1.7 * older && recent > 0.002 && sinceStroke > 0.050 * fs;
        // what it is compared with is some 8 ms old
        block = std::max(block, level);
        if (++blockCount >= (int) (0.004 * fs)) { blockCount = 0; past = middle; middle = block; block = 0; }
        older = std::max(older * olderFall, past);
        sinceStroke = std::min(sinceStroke + 1, 1 << 30);
        return stroke;
    }

    void toStroke()
    {
        sinceStroke = 0;
        const double home = nearest() + (ratio > 1 ? 0.005 * fs : 0);
        if (fade > 0.5) delay = next;
        if (delay < home + 0.001 * fs && ratio < 1) return;
        next = home; fade = 0; fadeStep = 1.0 / (0.003 * fs);
    }

    /** Something moved: hand back to the fast head, at the place that continues what is being heard. */
    void leaveTail()
    {
        onTail = false; tailStep = 1.0 / (0.010 * fs);
        const double from = nearest(), to = from + longest; const int points = (int) (0.018 * fs), coarse = std::max(1, (int) (fs / 12000));
        const auto fit = [&](double d, int step)
        {
            double xy = 0, yy = 1e-12;
            for (int k = 0; k < points; k += step)
            {
                const double a = heard[(size_t) ((write - 1 - k) & (size - 1))], b = sum[(size_t) ((write - 1 - (int) std::lround(d + ratio * k)) & (size - 1))];
                xy += a * b; yy += b * b;
            }
            return xy / std::sqrt(yy) * (1 - 0.05 * (d - from) / longest);
        };
        double best = from, score = -1e9;
        for (double d = from; d < to; d += coarse) if (const double m = fit(d, 2 * coarse); m > score) { score = m; best = d; }
        const double centre = best; score = -1e9;
        for (double d = std::max(from, centre - coarse); d <= centre + coarse; d += 1) if (const double m = fit(d, 2); m > score) { score = m; best = d; }
        delay = next = best; fade = -1; wait = 0;
    }

    inline double read(int c, double d) const
    {
        const double at = write - d;
        const int i = (int) std::floor(at);
        const double f = at - i;
        const auto s = [&](int k) { return (double) line[c][(size_t) ((i + k) & (size - 1))]; };
        const double a = s(-1), b = s(0), e = s(1), g = s(2);
        return b + 0.5 * f * (e - a + f * (2 * a - 5 * b + 4 * e - g + f * (3 * (b - e) + g - a)));
    }

    /** Looks for a jump; the closer the head is to the limit, the less picky. */
    void consider()
    {
        const bool down = ratio < 1;
        const double room = down ? delay - nearest() : 0;
        if (down ? room < 0.4 * longest : delay > nearest()) return;
        const int least = (int) (0.003 * fs), most = down ? (int) room : (int) longest;
        if (most <= least) return;
        const bool must = down ? room >= longest : true;
        const int window = (int) (0.022 * fs), from = write - (int) delay, coarse = std::max(1, (int) (fs / 12000));
        const auto s = [this](int i) { return (double) sum[(size_t) (i & (size - 1))]; };
        const auto match = [&](int lag, int step)
        {
            double xy = 0, xx = 1e-12, yy = 1e-12;
            const int start = down ? from + lag : from;        // the later of the two places
            for (int k = 0; k < window; k += step)
            {
                const double a = s(start - k), b = s(start - k - lag);
                xy += a * b; xx += a * a; yy += b * b;
            }
            return xy / std::sqrt(xx * yy);
        };
        int best = most; double score = -2;
        const auto longer = [&](int lag) { return 0.03 * lag / longest; };
        for (int lag = least; lag <= most; lag += coarse)
            if (const double m = match(lag, coarse * 2) + longer(lag); m > score) { score = m; best = lag; }
        if (! must && score - longer(best) < 0.998 - 0.10 * std::pow(room / longest, 6.0)) return;
        const int centre = best; score = -2;
        for (int lag = std::max(least, centre - coarse); lag <= std::min(most, centre + coarse); ++lag)
            if (const double m = match(lag, 1); m > score) { score = m; best = lag; }
        const double p = match(best - 1, 1), r = match(best + 1, 1), bend = p - 2 * score + r;
        next = delay + (down ? -1 : 1) * (best + (bend < -1e-9 ? std::clamp(0.5 * (p - r) / bend, -0.5, 0.5) : 0.0));
        fade = 0; fadeStep = 1.0 / (fadeTime * fs);
    }

    SteadyShift tail;
    std::vector<float> line[2], sum, shifted, heard;
    double fs = 48000, ratio = 1, delay = 4, next = 4, fade = -1, fadeStep = 0, mix = 0, mixStep = 0, longest = 1440, tailMix = 0, tailStep = 0.002;
    double recent = 0, older = 0, recentFall = 0, olderFall = 0, block = 0, middle = 0, past = 0;
    int size = 16384, write = 0, semitones = 0, sinceStroke = 0, blockCount = 0, wait = 0;
    bool onTail = false;
};

/** The audio thread only stores samples, the note is worked out by whoever asks. */
class Tuner
{
public:
    void prepare(double sampleRate) { fs = sampleRate; for (auto& v : ring) v = 0.0f; }

    inline void push(float x)
    {
        const int i = position.load(std::memory_order_relaxed);
        ring[(size_t) i].store(x, std::memory_order_relaxed);
        position.store((i + 1) & (ringSize - 1), std::memory_order_release);
    }

    /** Frequency of the string that is ringing, or 0. */
    double detect()
    {
        const int step = std::max(1, (int) std::lround(fs.load() / 12000.0));
        const double rate = fs.load() / step;
        const int window = 1400, maxLag = (int) (rate / 27.0), minLag = (int) (rate / 700.0), count = window + maxLag + 2;
        std::vector<double> x((size_t) count);
        Biquad a, b; a.lowPass(fs.load(), 1100, 0.541); b.lowPass(fs.load(), 1100, 1.307);
        const int settle = 400, total = std::min(ringSize - 1, count * step + settle);
        int from = position.load(std::memory_order_acquire) - total + ringSize;
        double energy = 0;
        for (int i = 0; i < total; ++i)
        {
            const double y = b.process(a.process(ring[(size_t) ((from + i) & (ringSize - 1))].load(std::memory_order_relaxed)));
            const int k = i - (total - count * step);
            if (k >= 0 && k % step == 0) { x[(size_t) (k / step)] = y; energy += y * y; }
        }
        if (energy / count < 2.0e-7) return 0;      // about -67 dBFS

        std::vector<double> n((size_t) maxLag + 2);
        for (int lag = 0; lag <= maxLag + 1; ++lag)
        {
            double r = 0, m = 1e-12;
            for (int i = 0; i < window; ++i) { const double p = x[(size_t) i], q = x[(size_t) (i + lag)]; r += p * q; m += p * p + q * q; }
            n[(size_t) lag] = 2 * r / m;
        }
        int lag = 1;
        while (lag < maxLag && n[(size_t) lag] > 0) ++lag;
        double highest = 0;
        for (int i = std::max(lag, minLag); i <= maxLag; ++i) highest = std::max(highest, n[(size_t) i]);
        if (highest < 0.80) return 0;
        const auto isPeak = [&](int i) { return n[(size_t) i] >= n[(size_t) i - 1] && n[(size_t) i] > n[(size_t) i + 1]; };
        const auto refine = [&](int i)
        {
            const double p = n[(size_t) i - 1], q = n[(size_t) i], s = n[(size_t) i + 1];
            return i + 0.5 * (p - s) / (p - 2 * q + s);
        };
        for (int i = std::max(lag, minLag); i <= maxLag; ++i)
            if (isPeak(i) && n[(size_t) i] > 0.93 * highest)
            {
                double period = refine(i);
                // Later repeats of the same peak give a finer reading
                for (int k = 2; k * period < maxLag - 1; ++k)
                {
                    int j = (int) std::lround(k * period);
                    while (j < maxLag && n[(size_t) j + 1] > n[(size_t) j]) ++j;
                    while (j > 1 && n[(size_t) j - 1] > n[(size_t) j]) --j;
                    if (j >= maxLag || std::abs(j - k * period) > 2.5 || n[(size_t) j] < 0.85 * highest) break;
                    period = refine(j) / k;
                }
                return rate / period;
            }
        return 0;
    }

private:
    static constexpr int ringSize = 65536;
    std::vector<std::atomic<float>> ring = std::vector<std::atomic<float>>(ringSize);
    std::atomic<int> position { 0 };
    std::atomic<double> fs { 48000 };
};
}
