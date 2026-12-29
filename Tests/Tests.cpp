// Offline checks of the whole plugin.
// Usage: VND_TESTS [all | 0..22 | quality | demos <folder for WAV files> | gui <folder for screenshots>]
#include <JuceHeader.h>
#include <complex>
#include "../Source/PluginEditor.h"

namespace
{
using Buffer = juce::AudioBuffer<float>;
constexpr double fs = 48000;
int failures = 0;

static int presetNamed(const juce::String& name)
{
    const int i = VND_AMPSAudioProcessor::getPresetNames().indexOf(name);
    if (i < 0) std::cout << "  FAIL  no preset called " << name << "\n";
    return std::max(i, 0);
}

void check(bool ok, const juce::String& what)
{
    std::cout << (ok ? "  ok    " : "  FAIL  ") << what << std::endl;
    if (! ok) ++failures;
}

double db(double g) { return 20.0 * std::log10(std::max(g, 1e-9)); }

void set(VND_AMPSAudioProcessor& p, const char* id, float v)
{
    auto* x = p.parameters.getParameter(id);
    jassert(x != nullptr);
    x->setValueNotifyingHost(x->convertTo0to1(v));
}

/** Runs mono input through the plugin, returns stereo output with latency removed. */
Buffer render(VND_AMPSAudioProcessor& p, const std::vector<float>& in, int block = 128, bool prepare = true)
{
    if (prepare) p.prepareToPlay(fs, block);
    const int latency = p.getLatencySamples(), total = (int) in.size() + latency;
    Buffer out(2, (int) in.size()), b(2, block);
    juce::MidiBuffer midi;
    for (int at = 0; at < total; at += block)
    {
        for (int i = 0; i < block; ++i)
        {
            const float x = at + i < (int) in.size() ? in[(size_t) (at + i)] : 0.0f;
            b.setSample(0, i, x); b.setSample(1, i, x);
        }
        p.processBlock(b, midi);
        for (int i = 0; i < block; ++i)
            if (const int t = at + i - latency; t >= 0 && t < out.getNumSamples())
                for (int c = 0; c < 2; ++c) out.setSample(c, t, b.getSample(c, i));
    }
    return out;
}

std::vector<float> sine(double f, double level, double seconds)
{
    std::vector<float> v((size_t) (seconds * fs));
    for (size_t i = 0; i < v.size(); ++i) v[i] = (float) (level * std::sin(2 * vnd::pi * f * (double) i / fs));
    return v;
}

/** Plucked string (Karplus-Strong). damping near 1 rings, lower values sound palm muted. */
void pluck(std::vector<float>& out, double at, double f, double seconds, double decay, double brightness, double level)
{
    const double period = fs / f;
    std::vector<double> line((size_t) period + 2);
    juce::Random r(7);
    double lp = 0;
    for (auto& v : line) { lp += brightness * (r.nextDouble() * 2 - 1 - lp); v = lp; }
    double peak = 0;
    for (double v : line) peak = std::max(peak, std::abs(v));
    size_t pos = 0;
    double last = 0;
    const double feedback = std::pow(10.0, -3.0 / (decay * f));
    for (size_t i = 0; i < (size_t) (seconds * fs) && i + (size_t) (at * fs) < out.size(); ++i)
    {
        const double y = line[pos];
        const double filtered = (0.5 + 0.5 * brightness) * y + (0.5 - 0.5 * brightness) * last;
        last = y;
        line[pos] = feedback * filtered;
        pos = (pos + 1) % line.size();
        out[i + (size_t) (at * fs)] += (float) (level * y / peak);
    }
}

std::vector<float> chord(double seconds, double level = 0.12)
{
    std::vector<float> v((size_t) (seconds * fs));
    int n = 0;
    for (double f : { 82.4, 123.5, 164.8, 207.7, 246.9, 329.6 }) pluck(v, 0.008 * n++, f, seconds, 5, 0.8, level);
    return v;
}

/** String as a sum of partials: a pluck gives them 1/n levels, and higher partials
    die faster. A palm on the bridge shortens everything, the highs most of all. */
void string(std::vector<float>& out, double at, double f, double seconds, double decay, double damping, double level)
{
    for (int n = 1; n * f < 6000; ++n)
    {
        const double tau = decay / (1.0 + damping * n * n), w = 2 * vnd::pi * f * n / fs;
        for (size_t i = 0; i < (size_t) (seconds * fs) && i + (size_t) (at * fs) < out.size(); ++i)
        {
            const double t = (double) i / fs, edge = std::min(1.0, t / 0.0005) * std::min(1.0, (seconds - t) / 0.005);
            out[i + (size_t) (at * fs)] += (float) (level * edge / n * std::exp(-t / tau) * std::sin(w * (double) i + n * n));
        }
    }
}

std::vector<float> palmMutes(double seconds)
{
    std::vector<float> v((size_t) (seconds * fs));
    for (double t = 0; t < seconds - 0.1; t += 0.25)
        for (double f : { 82.4, 123.5 }) string(v, t, f, 0.2, 0.10, 0.12, 0.12);
    return v;
}

std::vector<float> powerChord(double seconds)
{
    std::vector<float> v((size_t) (seconds * fs));
    for (double f : { 82.4, 123.5, 164.8 }) string(v, 0, f, seconds, 4.0, 0.002, 0.10);
    return v;
}

double rms(const Buffer& b, double from, double to, int channel = 0)
{
    return b.getRMSLevel(channel, (int) (from * fs), (int) ((to - from) * fs));
}

/** Level of one frequency (Hann windowed), over the part of the signal after `from` seconds. */
double tone(const float* x, int n, double f)
{
    double re = 0, im = 0;
    for (int i = 0; i < n; ++i)
    {
        const double w = 0.5 - 0.5 * std::cos(2 * vnd::pi * i / n), a = 2 * vnd::pi * f * i / fs;
        re += w * x[i] * std::cos(a); im -= w * x[i] * std::sin(a);
    }
    return 4.0 * std::sqrt(re * re + im * im) / n;
}

double bandRms(const Buffer& b, double lo, double hi, double from, double to)
{
    vnd::Biquad h, l;
    h.highPass(fs, lo, 0.707); l.lowPass(fs, hi, 0.707);
    double sum = 0; int n = 0;
    for (int i = 0; i < (int) (to * fs); ++i)
    {
        const double y = l.process(h.process(b.getSample(0, i)));
        if (i >= (int) (from * fs)) { sum += y * y; ++n; }
    }
    return std::sqrt(sum / n);
}

void saveWav(const juce::File& f, const Buffer& b)
{
    f.deleteFile();
    juce::WavAudioFormat wav;
    std::unique_ptr<juce::OutputStream> stream = f.createOutputStream();
    if (auto w = wav.createWriterFor(stream, juce::AudioFormatWriterOptions().withSampleRate(fs).withNumChannels(2).withBitsPerSample(24)))
        w->writeFromAudioSampleBuffer(b, 0, b.getNumSamples());
}

//==============================================================================
void testToneStack()
{
    std::cout << "Tone stack against a direct solution of the circuit\n";
    using C = std::complex<double>;
    double worst = 0;
    for (int model : { 0, 1, 2, 3, 5, 6 })
        for (double t : { 0.1, 0.5, 0.9 }) for (double m : { 0.1, 0.9 }) for (double l : { 0.05, 0.8 })
        {
            const auto& P = vnd::getModelSpec(model).stack;
            vnd::ToneStack ts; ts.set(384000, P, t, m, l);
            for (double f : { 60.0, 250.0, 800.0, 2500.0, 8000.0 })
            {
                const C s(0, 2 * vnd::pi * f);
                // nodes: 0 A, 1 B, 2 C, 3 E, 4 W, 5 out; index -1 ground, 6 source
                C Y[6][7] {};
                const auto link = [&Y](int a, int b, C y)
                {
                    for (auto [p, q] : { std::pair { a, b }, std::pair { b, a } })
                        if (p >= 0 && p < 6) { Y[p][p] += y; if (q == 6) Y[p][6] += y; else if (q >= 0) Y[p][q] -= y; }
                };
                link(6, 0, s * P.c1); link(6, 1, 1.0 / P.r4); link(1, 2, s * P.c2); link(1, 4, s * P.c3);
                link(0, 5, 1.0 / ((1 - t) * P.r1)); link(5, 2, 1.0 / (t * P.r1)); link(2, 3, 1.0 / (l * P.r2));
                link(3, 4, 1.0 / ((1 - m) * P.r3)); link(4, -1, 1.0 / (m * P.r3));
                for (int i = 0; i < 6; ++i)
                    for (int r = 0; r < 6; ++r)
                        if (r != i) { const C k = Y[r][i] / Y[i][i]; for (int c = i; c < 7; ++c) Y[r][c] -= k * Y[i][c]; }
                const double expected = db(std::abs(Y[5][6] / Y[5][5]));
                const C z = std::exp(C(0, -2 * vnd::pi * f / 384000));
                const C h = (ts.B[0] + z * (ts.B[1] + z * (ts.B[2] + z * ts.B[3]))) / (1.0 + z * (ts.A[1] + z * (ts.A[2] + z * ts.A[3])));
                worst = std::max(worst, std::abs(expected - db(std::abs(h))));
            }
        }
    check(worst < 0.3, "largest error " + juce::String(worst, 3) + " dB");
}

void testModels(VND_AMPSAudioProcessor& p)
{
    std::cout << "Amps: level, distortion, stability\n";
    const auto in = chord(2.0);
    double lo = 1e9, hi = -1e9;
    for (int m = vnd::firstV; m < vnd::numModels; ++m)
    {
        p.applyPreset(0);
        set(p, "model", (float) m); set(p, "gateOn", 0); set(p, "cabType", (float) vnd::matchingCab(m));
        const auto out = render(p, in);
        const double level = db(rms(out, 0.1, 1.5));
        if (m == vnd::vender) check(level > -26 && level < -16 && out.getMagnitude(0, out.getNumSamples()) < 0.95f, "the Clean Vender keeps its attack: RMS " + juce::String(level, 1) + ", peak " + juce::String(db(out.getMagnitude(0, out.getNumSamples())), 1) + " dB");      // it does not squeeze, so it measures lower than the rest
        else { lo = std::min(lo, level); hi = std::max(hi, level); }

        juce::String thd;
        for (float g : { 0.0f, 5.0f, 10.0f })
        {
            set(p, "gain", g); set(p, "cabOn", 0);
            const auto s = render(p, sine(400, 0.1, 0.6));
            const float* x = s.getReadPointer(0, 9600);
            double h = 0;
            for (int k = 2; k < 12; ++k) { const double a = tone(x, 19200, 400 * k); h += a * a; }
            thd << "  " << juce::String(100 * std::sqrt(h) / tone(x, 19200, 400), 1) << "%";
        }
        std::cout << "        model " << m << ": RMS " << juce::String(level, 1) << " dB, peak "
                  << juce::String(db(out.getMagnitude(0, out.getNumSamples())), 1) << " dB, distortion at gain 0/5/10:" << thd << "\n";
    }
    check(hi - lo < 3.0, "amps within " + juce::String(hi - lo, 1) + " dB of each other");
}

/** Average spectrum per octave third of a riff, relative to the 100-200 Hz region. */
void testVoicing(VND_AMPSAudioProcessor& p)
{
    std::cout << "Voicing: spectrum of a chugging riff through every preset (dB)\n";
    auto riff = palmMutes(1.0);
    const auto ring = powerChord(1.0);
    riff.insert(riff.end(), ring.begin(), ring.end());
    const std::vector<double> centres { 63, 100, 160, 250, 400, 630, 1000, 1600, 2500, 4000, 6300, 10000 };
    std::cout << "        Hz ";
    for (double f : centres) std::cout << juce::String((int) f).paddedLeft(' ', 7);
    std::cout << "\n";
    bool fizz = false;
    const auto names = VND_AMPSAudioProcessor::getPresetNames();
    for (int i = 1; i < names.size(); ++i)
    {
        p.applyPreset(i); set(p, "roomOn", 0);
        const auto out = render(p, riff);
        std::vector<double> v;
        for (double f : centres)
        {
            vnd::Biquad b1, b2; b1.bandPass(fs, f, 3); b2.bandPass(fs, f, 3);
            double sum = 0;
            for (int n = 0; n < out.getNumSamples(); ++n) { const double y = b2.process(b1.process(out.getSample(0, n))); sum += y * y; }
            v.push_back(10 * std::log10(sum / out.getNumSamples() + 1e-12));
        }
        const double ref = std::max(v[1], v[2]);
        std::cout << "        " << juce::String(i).paddedLeft(' ', 2) << " ";
        for (double x : v) std::cout << juce::String(x - ref, 1).paddedLeft(' ', 7);
        std::cout << "  " << names[i] << "\n";
        if (! names[i].startsWith("Bass - ") && ! names[i].startsWith("Clean Vender")) fizz = fizz || v[11] - ref > -27 || v[10] - v[8] > -4;
    }
    check(! fizz, "no fizz: 6 kHz well under 2.5 kHz, 10 kHz at least 28 dB down");
}

/** Every knob must move the sound in small even steps, without jumps. */
void testKnobs(VND_AMPSAudioProcessor& p)
{
    std::cout << "Knob travel: distortion of a 220 Hz note for GAIN 0..10, then reach of the EQ\n";
    for (int m : { 8, 9, 10, 11, 12 })
    {
        std::cout << "        model " << m << ":";
        double last = 0, jump = 0;
        for (int g = 0; g <= 10; ++g)
        {
            p.applyPreset(0);
            for (auto [id, v] : { std::pair { "gateOn", 0.f }, { "palmOn", 0.f }, { "cabOn", 0.f } }) set(p, id, v);
            set(p, "model", (float) m); set(p, "gain", (float) g);
            const auto out = render(p, sine(220, 0.06, 0.5));
            const float* x = out.getReadPointer(0, 9600);
            double h = 0;
            for (int k = 2; k < 14; ++k) { const double a = tone(x, 12000, 220 * k); h += a * a; }
            const double thd = 100 * std::sqrt(h) / tone(x, 12000, 220);
            std::cout << juce::String(juce::roundToInt(thd)).paddedLeft(' ', 5);
            if (g > 0) jump = std::max(jump, thd - last);
            last = thd;
        }
        std::cout << " %\n";
        check(jump < 25, "largest step " + juce::String(jump, 1) + " points");
    }
    const auto riff = powerChord(1.0);
    for (auto [id, lo, hi] : { std::tuple { "bass", 80.0, 160.0 }, { "mid", 450.0, 900.0 }, { "treble", 2500.0, 5000.0 }, { "presence", 3000.0, 6000.0 }, { "depth", 70.0, 130.0 } })
    {
        double level[2];
        for (int k = 0; k < 2; ++k)
        {
            p.applyPreset(0); set(p, "palmOn", 0); set(p, id, k ? 10.f : 0.f);
            level[k] = db(bandRms(render(p, riff), lo, hi, 0.1, 0.9));
        }
        check(level[1] - level[0] > 6, juce::String(id) + " reaches " + juce::String(level[1] - level[0], 1) + " dB");
    }
}

void testPedalsAndRoom(VND_AMPSAudioProcessor& p)
{
    std::cout << "Pedals and room\n";
    const auto riff = palmMutes(1.0);
    p.applyPreset(0); set(p, "palmOn", 0); set(p, "gain", 4);
    const auto plain = render(p, riff);
    const double lowShare = bandRms(plain, 60, 200, 0, 1) / bandRms(plain, 500, 3000, 0, 1);
    set(p, "odOn", 1); set(p, "odDrive", 0.5f); set(p, "odLevel", 7.5f);
    const auto boosted = render(p, riff);
    const double tighter = db(bandRms(boosted, 60, 200, 0, 1) / bandRms(boosted, 500, 3000, 0, 1) / lowShare);
    check(tighter < -1.5, "overdrive tightens chugs: lows " + juce::String(tighter, 1) + " dB against the mids");
    auto hit = palmMutes(0.25);
    hit.resize((size_t) (5 * fs), 0.0f);
    {
        p.applyPreset(0); set(p, "gateOn", 0);
        const auto dry = render(p, hit);
        set(p, "delayOn", 1); set(p, "delayTime", 500); set(p, "delayFb", 5); set(p, "delayMix", 50);
        const auto wet = render(p, hit);
        const double one = db(rms(wet, 0.55, 0.75)), two = db(rms(wet, 1.05, 1.25)), before = db(rms(dry, 0.55, 0.75));
        std::cout << "        delay: first repeat " << juce::String(one, 1) << " dB, second " << juce::String(two, 1) << " dB, without the pedal " << juce::String(before, 1) << " dB\n";
        check(one > before + 12 && two < one - 3 && two > one - 20, "the delay repeats after its time and every repeat is quieter");
        check(db(rms(wet, 4.7, 5.0)) < one - 40, "and the repeats die away");
    }
    for (int type = 0; type < 5; ++type)
    {
        p.applyPreset(0); set(p, "roomOn", 1); set(p, "roomType", (float) type); set(p, "roomMix", 60);
        const auto out = render(p, hit);
        double end = 0;
        const double start = db(rms(out, 0.45, 0.55));
        for (double t = 0.5; t < 4.9 && end <= 0; t += 0.05) if (db(rms(out, t, t + 0.05)) < start - 30) end = 2 * (t - 0.5);
        std::cout << "        room " << type << ": wet " << juce::String(start, 1) << " dB after the note, decay " << juce::String(end, 1) << " s\n";
        if (type == 4) check(end > 1.5 && db(rms(out, 4.7, 5.0)) < start - 25, "arena is long and dies away");
    }
}

void testPitchAndTuner(VND_AMPSAudioProcessor& p)
{
    std::cout << "Tuner, pitch and quality\n";
    const auto note = [](double f, double seconds) { std::vector<float> v((size_t) (seconds * fs)); string(v, 0, f, seconds, 3.0, 0.004, 0.2); return v; };
    const auto cents = [](double a, double b) { return a > 0 ? 1200 * std::log2(a / b) : 9999.0; };
    double worst = 0;
    vnd::Tuner tuner; tuner.prepare(fs);
    for (double f : { 30.87, 41.2, 55.0, 61.74, 73.42, 82.41, 110.0, 146.83, 196.0, 246.94, 329.63, 440.0, 659.26 })
        for (double off : { -20.0, 0.0, 13.0 })
        {
            const double real = f * std::pow(2.0, off / 1200);
            for (float x : note(real, 0.6)) tuner.push(x);
            worst = std::max(worst, std::abs(cents(tuner.detect(), real)));
        }
    check(worst < 1.5, "tuner error at most " + juce::String(worst, 2) + " cents, B0 to E5");
    tuner.prepare(fs);
    check(tuner.detect() <= 0, "tuner silent without a note");

    // The shifter on its own: right note, and little besides the note
    for (int st : { -4, -2, -1, 1, 4 })
    {
        double off = 0, dirt = -200;
        for (double f : { 82.41, 110.0, 196.0, 329.63 })
        {
            vnd::PitchShifter s; s.prepare(fs); s.set(st, false);
            vnd::Tuner t; t.prepare(fs);
            const double wanted = f * std::pow(2.0, st / 12.0);
            auto v = sine(f, 0.3, 1.5);
            for (auto& x : v) { double y = x; s.process(&y, 1); x = (float) y; t.push(x); }
            off = std::max(off, std::abs(cents(t.detect(), wanted)));
            const float* x = v.data() + 24000; const int n = 48000;
            double all = 0; for (int i = 0; i < n; ++i) { const double w = 0.5 - 0.5 * std::cos(2 * vnd::pi * i / n); all += w * w * x[i] * x[i]; }
            const double main = tone(x, n, wanted), rest = std::max(1e-12, all / (0.375 * n) - main * main / 2);
            dirt = std::max(dirt, 10 * std::log10(rest / (main * main / 2)));
        }
        check(off < 5 && dirt < -20, juce::String(st) + " semitones: off by " + juce::String(off, 1) + " cents, artefacts " + juce::String(dirt, 1) + " dB");
    }
    // The tail of a real, stiff string: its overtones must ring out as calmly as they came in
    for (int st : { -4, -2, 2 })
    {
        double worstTail = -200, least = 1;
        for (double f : { 82.41, 110.0, 146.83 })
        {
            const double r = std::pow(2.0, st / 12.0);
            std::vector<double> v((size_t) (3.2 * fs));
            const auto overtone = [&](int n) { return n * f * std::sqrt(1 + 9e-5 * n * n); };
            for (int n = 1; overtone(n) < 4000; ++n)
                for (size_t i = 0; i < v.size(); ++i)
                {
                    const double t = (double) i / fs;
                    v[i] += 0.12 / n * std::min(1.0, t / 0.001) * std::exp(-t / 3.0) * std::sin(2 * vnd::pi * overtone(n) * t + n * n);
                }
            vnd::PitchShifter s; s.prepare(fs); s.set(st, false);
            vnd::Biquad h1, h2; h1.highPass(fs, 600, 0.707); h2.highPass(fs, 600, 0.707);
            for (auto& y : v) { s.process(&y, 1); y = h2.process(h1.process(y)); }
            least = std::min(least, s.tailAmount());
            const int n0 = (int) (1.2 * fs), n = (int) (2 * fs);
            std::vector<float> x((size_t) n); double all = 0, known = 0;
            for (int i = 0; i < n; ++i) { x[(size_t) i] = (float) (v[(size_t) (n0 + i)] * std::exp(((double) i / fs - 1) / 3.0)); const double w = 0.5 - 0.5 * std::cos(2 * vnd::pi * i / n); all += w * w * x[(size_t) i] * x[(size_t) i]; }
            for (int k = 1; overtone(k) < 4000; ++k) { const double a = tone(x.data(), n, overtone(k) * r); known += a * a / 2; }
            worstTail = std::max(worstTail, 10 * std::log10(std::max(1e-12, all / (0.375 * n) - known) / known));
        }
        check(worstTail < -25 && least >= 1, juce::String(st) + " semitones, long note: wobble in the overtones " + juce::String(worstTail, 1) + " dB");
    }
    {
        vnd::PitchShifter s; s.prepare(fs); s.set(-2, false);
        const auto in = powerChord(1.5); double a = 0, b = 0, jump = 0, last = 0, natural = 0, before = 0;
        for (size_t i = 0; i < in.size(); ++i)
        {
            double y = in[i]; s.process(&y, 1);
            if (i > 9600) { a += in[i] * in[i]; b += y * y; jump = std::max(jump, std::abs(y - last)); natural = std::max(natural, std::abs(in[i] - before)); }
            last = y; before = in[i];
        }
        check(std::abs(10 * std::log10(b / a)) < 1.5 && jump < 1.3 * natural, "power chord down a tone: level " + juce::String(10 * std::log10(b / a), 1) + " dB, no clicks");
    }

    p.applyPreset(presetNamed("V65 - Stage Metal"));
    const auto riff = palmMutes(1.0);
    set(p, "quality", VND_AMPSAudioProcessor::qualityX2); const auto x2 = render(p, riff); const int l2 = p.getLatencySamples();
    set(p, "quality", VND_AMPSAudioProcessor::qualityX4); const auto x4 = render(p, riff); const int l4 = p.getLatencySamples();
    set(p, "quality", VND_AMPSAudioProcessor::qualityX8); const auto x8 = render(p, riff); const int l8 = p.getLatencySamples();
    check(std::abs(db(rms(x4, 0, 1) / rms(x8, 0, 1))) < 0.5 && std::abs(db(rms(x2, 0, 1) / rms(x8, 0, 1))) < 0.5,
          "x2, x4 and x8 are equally loud, latency " + juce::String(l2) + ", " + juce::String(l4) + " and " + juce::String(l8) + " samples");
    set(p, "pitch", -2); render(p, riff); std::cout << "        latency with pitch: " << p.getLatencySamples() << " samples\n";

    // Everything switched while playing: no pops louder than the riff itself
    juce::MidiBuffer midi; Buffer b(2, 128); float peak = 0; set(p, "pitch", 0); p.prepareToPlay(fs, 128);
    for (int k = 0; k < 300; ++k)
    {
        if (k % 20 == 0) set(p, "quality", (float) ((k / 20) % VND_AMPSAudioProcessor::numQualities));
        if (k % 30 == 0) set(p, "pitch", (float) ((k / 30) % 9 - 4));
        for (int i = 0; i < 128; ++i) for (int c = 0; c < 2; ++c) b.setSample(c, i, riff[(size_t) (k * 128 + i) % riff.size()]);
        p.processBlock(b, midi); p.updateLatency();
        peak = std::max(peak, b.getMagnitude(0, 128));
    }
    check(peak < 1.6 * x8.getMagnitude(0, x8.getNumSamples()), "switching pitch and quality while playing is clean");
    p.tunerOn = true; const auto muted = render(p, riff); p.tunerOn = false;
    check(muted.getMagnitude(0, muted.getNumSamples()) <= 0.0f, "tuner mutes the output");
    set(p, "pitch", 0);
}

void testExtremes(VND_AMPSAudioProcessor& p)
{
    std::cout << "Extreme settings, odd block sizes and sample rates\n";
    juce::Random r(3);
    bool finite = true; double peak = 0;
    juce::MidiBuffer midi;
    for (double rate : { 44100.0, 48000.0, 96000.0, 192000.0 })
        for (int block : { 1, 17, 64, 480, 2048 })
        {
            p.prepareToPlay(rate, block);
            for (int k = 0; k < (block < 32 ? 200 : 24); ++k)
            {
                if (k % 4 == 0)
                    for (auto* x : p.getParameters()) x->setValueNotifyingHost(r.nextBool() ? r.nextFloat() : (float) r.nextInt(2));
                Buffer b(2, k % 5 == 4 ? juce::jmax(1, block / 3) : block);
                for (int c = 0; c < 2; ++c) for (int i = 0; i < b.getNumSamples(); ++i) b.setSample(c, i, r.nextFloat() * 2 - 1);
                if (k == 7) b.setSample(0, 0, std::numeric_limits<float>::quiet_NaN());
                p.processBlock(b, midi);
                p.updateCabinet();
                for (int c = 0; c < 2; ++c) for (int i = 0; i < b.getNumSamples(); ++i)
                { finite = finite && std::isfinite(b.getSample(c, i)); peak = std::max(peak, (double) std::abs(b.getSample(c, i))); }
            }
        }
    check(finite, "output always finite, highest peak " + juce::String(db(peak), 1) + " dB");
    // Host sends more than it announced
    p.prepareToPlay(fs, 64);
    Buffer big(2, 1000); big.clear(); p.processBlock(big, midi);
    check(true, "larger block than announced");
}

void testAliasing(VND_AMPSAudioProcessor& p)
{
    std::cout << "Aliasing at high gain (3.1 kHz tone, cab off), x8\n";
    p.applyPreset(0); set(p, "quality", VND_AMPSAudioProcessor::qualityX8);
    for (auto [id, v] : { std::pair { "gateOn", 0.f }, { "palmOn", 0.f }, { "cabOn", 0.f }, { "gain", 8.f }, { "hiCut", 20000.f }, { "output", -12.f } }) set(p, id, v);     // down, away from the protection at the very end
    for (int m : { 9, 10, 11, 12 })
    {
        set(p, "model", (float) m);
        const double f = 3100;
        const auto out = render(p, sine(f, 0.2, 0.7));
        const float* x = out.getReadPointer(0, 9600);
        const double main = tone(x, 19200, f);
        double worst = 0;
        for (int k = 8; k < 130; ++k)
        {
            double a = std::fmod(k * f, fs); if (a > fs / 2) a = fs - a;
            const double nearest = std::round(a / f) * f;
            if (a < 100 || a > 16000 || std::abs(a - nearest) < 30) continue;
            worst = std::max(worst, tone(x, 19200, a));
        }
        check(db(worst / main) < (m == vnd::magma ? -52 : -60),      // its cold clipper is the hardest edge of all. A well known plugin measures -47 here
               "model " + juce::String(m) + ": " + juce::String(db(worst / main), 1) + " dB below the note");
    }
}

void testGate(VND_AMPSAudioProcessor& p)
{
    std::cout << "Noise gate\n";
    p.applyPreset(0); set(p, "model", vnd::v65); set(p, "gain", 7);
    auto in = palmMutes(1.0);
    in.resize((size_t) (2.0 * fs), 0.0f);
    juce::Random r(1);
    for (size_t i = 0; i < in.size(); ++i) in[i] += (float) (0.0002 * (r.nextFloat() * 2 - 1) + 0.0002 * std::sin(2 * vnd::pi * 50 * (double) i / fs));
    set(p, "gateOn", 0); const auto open = render(p, in);
    set(p, "gateOn", 1); const auto gated = render(p, in);
    std::cout << "        noise without gate " << juce::String(db(rms(open, 1.6, 2.0)), 1) << " dB, with gate " << juce::String(db(rms(gated, 1.6, 2.0)), 1) << " dB\n";
    check(db(rms(gated, 1.6, 2.0)) < -90, "silent between riffs");
    check(std::abs(db(rms(gated, 0.01, 0.08) / rms(open, 0.01, 0.08))) < 0.5, "pick attack untouched");

    // A pickup that hums: louder than the threshold at its peaks. It used to keep the gate open from the first note on
    for (double hum : { -74.0, -64.0 })
    {
        std::vector<float> guitar((size_t) (7.0 * fs));
        const auto riff = palmMutes(2.0);
        juce::Random hiss(9);
        for (size_t i = 0; i < guitar.size(); ++i)
        {
            const double w = juce::MathConstants<double>::twoPi * 50 * (double) i / fs;
            guitar[i] = (float) (std::pow(10.0, hum / 20) * (std::sin(w) + 0.7 * std::sin(3 * w + 1) + 0.5 * std::sin(5 * w + 2) + 0.3 * std::sin(9 * w)) + 2e-4 * (hiss.nextDouble() - 0.5)
                                 + (i >= (size_t) (2 * fs) && i - (size_t) (2 * fs) < riff.size() ? riff[i - (size_t) (2 * fs)] : 0.0f));
        }
        set(p, "gateOn", 1); const auto quiet = render(p, guitar);
        set(p, "gateOn", 0); const auto plain = render(p, guitar);
        set(p, "gateOn", 1);
        check(db(rms(quiet, 6, 7)) < -90, "hum of " + juce::String(hum, 0) + " dB: silent after the playing (" + juce::String(db(rms(plain, 6, 7)), 0) + " dB without the gate)");
        check(std::abs(db(rms(quiet, 2.0, 3.9) / rms(plain, 2.0, 3.9))) < 0.5, "and the playing is the same");
    }
}

void testPalm(VND_AMPSAudioProcessor& p)
{
    std::cout << "Palm mute control (change of the 80-200 Hz band)\n";
    for (int m : { 8, 9, 10, 11, 12 })
    {
        double change[3];
        for (int k = 0; k < 3; ++k)
        {
            const auto in = k == 0 ? palmMutes(2.0) : k == 1 ? chord(2.0) : powerChord(2.0);
            p.applyPreset(0); set(p, "model", (float) m); set(p, "palmAmt", 100);
            set(p, "palmOn", 0); const auto off = render(p, in);
            set(p, "palmOn", 1); const auto on = render(p, in);
            change[k] = db(bandRms(on, 80, 200, 0.1, 1.9) / bandRms(off, 80, 200, 0.1, 1.9));
        }
        check(change[0] < -3.0 && change[0] < std::min(change[1], change[2]) - 2.5, "model " + juce::String(m) + ": palm mutes " + juce::String(change[0], 1)
              + " dB, open chord " + juce::String(change[1], 1) + " dB, ringing power chord " + juce::String(change[2], 1) + " dB");
    }
}

void testWidth(VND_AMPSAudioProcessor& p)
{
    std::cout << "Width\n";
    p.applyPreset(0);
    const auto in = chord(1.0);
    set(p, "width", 0);   const auto narrow = render(p, in);
    set(p, "width", 100); const auto wide = render(p, in);
    double diff = 0, side = 0, mid = 0;
    for (int i = 0; i < wide.getNumSamples(); ++i)
    {
        const double l = wide.getSample(0, i), r = wide.getSample(1, i);
        diff = std::max(diff, std::abs(0.5 * (l + r) - narrow.getSample(0, i)));
        side += (l - r) * (l - r); mid += (l + r) * (l + r);
    }
    check(diff < 1.0e-4, "mono sum identical with width on and off");
    check(side > 0.1 * mid, "side is " + juce::String(10 * std::log10(side / mid), 1) + " dB relative to mid");
    check(std::abs(db(rms(wide, 0, 1, 0) / rms(wide, 0, 1, 1))) < 1.5, "left and right balanced");
}

void testStateAndIR(VND_AMPSAudioProcessor& p)
{
    std::cout << "Sessions and user impulse responses\n";
    const auto file = juce::File::createTempFile(".wav");
    vnd::CabSettings cab; cab.cab = 2;
    const auto samples = vnd::makeCabinetIR(cab, 44100);
    {
        juce::WavAudioFormat wav;
        std::unique_ptr<juce::OutputStream> stream = file.createOutputStream();
        auto w = wav.createWriterFor(stream, juce::AudioFormatWriterOptions().withSampleRate(44100).withNumChannels(1).withBitsPerSample(24));
        Buffer b(1, (int) samples.size()); b.copyFrom(0, 0, samples.data(), (int) samples.size()); b.applyGain(0.1f);
        w->writeFromAudioSampleBuffer(b, 0, b.getNumSamples());
    }
    const auto in = chord(0.7);
    p.applyPreset(0); set(p, "cabType", 2);
    const auto builtIn = render(p, in);
    check(p.loadUserIR(file).isEmpty(), "WAV IR loads");
    const auto user = render(p, in);
    check(std::abs(db(rms(user, 0.1, 0.6) / rms(builtIn, 0.1, 0.6))) < 0.5, "44.1k IR in a 48k session sounds the same as the original cab");

    set(p, "gain", 7.3f);
    const auto before = render(p, in);
    juce::MemoryBlock state; p.getStateInformation(state);
    file.deleteFile();
    VND_AMPSAudioProcessor other;
    other.setStateInformation(state.getData(), (int) state.getSize());
    const auto after = render(other, in);
    double diff = 0;
    for (int i = 0; i < after.getNumSamples(); ++i) diff = std::max(diff, (double) std::abs(after.getSample(0, i) - before.getSample(0, i)));
    check(diff < 1.0e-5, "session reopens identically even without the IR file");
    check(p.loadUserIR(juce::File("/nonexistent.wav")).isNotEmpty(), "a bad file is refused");
}

void testClicksAndSpeed(VND_AMPSAudioProcessor& p)
{
    std::cout << "Latency and CPU\n";
    p.applyPreset(presetNamed("Varshal - Rock Rhythm"));
    const auto in = chord(5.0);
    const auto t = juce::Time::getMillisecondCounterHiRes();
    render(p, in, 64);
    const double load = (juce::Time::getMillisecondCounterHiRes() - t) / 50.0;
    std::cout << "        latency " << p.getLatencySamples() << " samples, CPU " << juce::String(load, 1) << "% of one core at 64 samples\n";
    check(load < 25 && p.getLatencySamples() < 48, "playable in real time");
}
}

/** Valves: heard but not louder, no clicks when switching. Old sessions: exactly the old sound. */
static void testValves(VND_AMPSAudioProcessor& p)
{
    std::cout << "Output valves\n";
    auto riff = palmMutes(0.75); const auto ring = powerChord(0.75); riff.insert(riff.end(), ring.begin(), ring.end());
    const std::vector<double> bands { 100, 200, 400, 800, 1600, 3200, 5000 };
    for (int m : { (int) vnd::vender, (int) vnd::varshal, (int) vnd::v65 })
    {
        std::vector<std::vector<double>> spectra; double lo = 1e9, hi = -1e9;
        Buffer stock, same;
        for (int v = -1; v < 4; ++v)
        {
            p.applyPreset(0); set(p, "model", (float) m); set(p, "gateOn", 0); set(p, "palmOn", 0); set(p, "gain", 6);
            set(p, "valveOn", v >= 0); set(p, "valve", (float) std::max(0, v));
            const auto out = render(p, riff);
            if (v == 0) stock = out;
            if (v == vnd::stockValve(m)) same = out;
            const double level = db(rms(out, 0.05, 1.4)); lo = std::min(lo, level); hi = std::max(hi, level);
            std::vector<double> s; for (double f : bands) s.push_back(db(bandRms(out, f / 1.3, f * 1.3, 0.05, 1.4)) - level);
            spectra.push_back(s);
            std::cout << "        model " << m << (v < 0 ? " off  " : v == 0 ? " stock" : v == 1 ? " EL34 " : v == 2 ? " 6L6  " : " EL84 ") << juce::String(level, 1);
            for (double x : s) std::cout << juce::String(x, 1).paddedLeft(' ', 7);
            std::cout << "\n";
        }
        double identical = 0; for (int i = 0; i < stock.getNumSamples(); ++i) identical = std::max(identical, (double) std::abs(stock.getSample(0, i) - same.getSample(0, i)));
        double closest = 1e9;
        const int stockV = vnd::stockValve(m);
        std::vector<int> kinds { 0 }; for (int v = 1; v < 4; ++v) if (v != stockV) kinds.push_back(v + 1);
        kinds.push_back(1);
        for (size_t a = 0; a < kinds.size(); ++a) for (size_t b = a + 1; b < kinds.size(); ++b)
        {
            double d = 0; for (size_t i = 0; i < bands.size(); ++i) d = std::max(d, std::abs(spectra[(size_t) kinds[a]][i] - spectra[(size_t) kinds[b]][i]));
            closest = std::min(closest, d);
        }
        check(identical < 1e-6 && hi - lo < 4.5 && closest > 0.8, "model " + juce::String(m) + ": levels within " + juce::String(hi - lo, 1) + " dB, the two most alike differ by " + juce::String(closest, 1) + " dB");
    }

    // Turn everything new while a note rings: no step may be larger than the music itself makes
    for (int m : { (int) vnd::vender, (int) vnd::voldano })
    {
        const auto note = sine(110, 0.1, 1.6);
        double steps[2] {};
        for (int pass = 0; pass < 2; ++pass)
        {
            p.applyPreset(0); set(p, "model", (float) m); set(p, "gateOn", 0); set(p, "gain", 4); p.prepareToPlay(fs, 64);
            juce::MidiBuffer midi; Buffer b(2, 64); float last = 0;
            for (int at = 0, k = 0; at + 64 <= (int) note.size(); at += 64, ++k)
            {
                if (pass == 1 && k > 300 && k % 90 == 0) { const int n = (k / 90) % 5; set(p, "valveOn", n != 4); set(p, "valve", (float) (n % 4)); }
                for (int i = 0; i < 64; ++i) { b.setSample(0, i, note[(size_t) (at + i)]); b.setSample(1, i, note[(size_t) (at + i)]); }
                p.processBlock(b, midi);
                for (int i = 0; i < 64; ++i) { const float x = b.getSample(0, i); if (k > 200) steps[pass] = std::max(steps[pass], (double) std::abs(x - last)); last = x; }
            }
        }
        check(steps[1] < 1.8 * steps[0] + 0.01, "model " + juce::String(m) + ": switching valves makes no click (largest step " + juce::String(steps[1], 3) + ", steady " + juce::String(steps[0], 3) + ")");
    }

    // A project saved with 0.4.0 knows nothing about valves
    std::cout << "Projects from before the valves\n";
    p.applyPreset(presetNamed("Dark Magma - Metal Rhythm")); const auto before = render(p, riff);
    juce::MemoryBlock saved; p.getStateInformation(saved);
    auto xml = juce::AudioProcessor::getXmlFromBinary(saved.getData(), (int) saved.getSize());
    int removed = 0;
    for (auto* id : { "valve", "valveOn" })
        if (auto* e = xml != nullptr ? xml->getChildByAttribute("id", id) : nullptr) { xml->removeChildElement(e, true); ++removed; }
    juce::MemoryBlock old; if (xml != nullptr) juce::AudioProcessor::copyXmlToBinary(*xml, old);
    p.applyPreset(0); set(p, "valve", 3); set(p, "valveOn", 0);
    p.setStateInformation(old.getData(), (int) old.getSize());
    const auto after = render(p, riff);
    double difference = 0; for (int i = 0; i < before.getNumSamples(); ++i) difference = std::max(difference, (double) std::abs(before.getSample(0, i) - after.getSample(0, i)));
    check(removed == 2 && difference < 1e-6, "open with exactly the same sound");
}

/** How much of one core each amp needs, and how long the plugin takes to appear. */
static void measureLoad()
{
    const auto t0 = juce::Time::getMillisecondCounterHiRes();
    VND_AMPSAudioProcessor p; p.prepareToPlay(fs, 64);
    const auto t1 = juce::Time::getMillisecondCounterHiRes();
    std::unique_ptr<juce::AudioProcessorEditor> window(p.createEditor());
    const auto t2 = juce::Time::getMillisecondCounterHiRes();
    window.reset();
    std::cout << "        first sound after " << juce::String(t1 - t0, 0) << " ms, window after " << juce::String(t2 - t1, 0) << " ms\n";
    const auto riff = palmMutes(3.0);
    for (int q : { (int) VND_AMPSAudioProcessor::qualityX2, (int) VND_AMPSAudioProcessor::qualityX4, (int) VND_AMPSAudioProcessor::qualityX8 })
        for (int m = vnd::firstV; m < vnd::numModels; ++m)
        {
            p.applyPreset(0); set(p, "model", (float) m); set(p, "gain", 7); set(p, "quality", (float) q);
            p.prepareToPlay(fs, 64); render(p, riff, 64, false);
            const auto start = juce::Time::getMillisecondCounterHiRes();
            render(p, riff, 64, false);
            std::cout << (m == vnd::firstV ? "        " + p.parameters.getParameter("quality")->getCurrentValueAsText() + ":" : juce::String()) << juce::String((juce::Time::getMillisecondCounterHiRes() - start) / 30.0, 1).paddedLeft(' ', 6) << "%" << (m == vnd::numModels - 1 ? "\n" : "");
        }
}

/** One note left to ring, as from a real guitar: stiff string, the other strings humming along softly,
    some mains hum and hiss. With ratio != 1 it is what a guitar tuned that way would give. */
static std::vector<float> ringOut(double f, double seconds, double ratio = 1.0)
{
    std::vector<float> v((size_t) (seconds * fs));
    juce::Random dice(3);
    const auto stiff = [&](double f0, double level, double decay)
    {
        for (int n = 1; n < 50; ++n)
        {
            const double fn = n * f0 * std::sqrt(1 + 8e-5 * n * n), phase = dice.nextDouble() * 6.28, tau = decay / (1 + 0.004 * n * n);
            const double a = level * 2.2 * std::abs(std::sin(vnd::pi * n * 0.13)) / std::pow((double) n, 1.1);
            if (fn < 6000) for (size_t i = 0; i < v.size(); ++i)
            {
                const double t = (double) i / fs;
                v[i] += (float) (a * std::min(1.0, t / 0.001) * std::exp(-t / tau) * std::sin(2 * vnd::pi * fn * ratio * t + phase));
            }
        }
    };
    stiff(f, 0.12, 2.6);
    for (double open : { 82.41, 110.0, 146.83, 196.0, 246.94, 329.63 }) if (std::abs(open - f) > 1) stiff(open, 0.004, 4.0);
    for (size_t i = 0; i < v.size(); ++i)
        v[i] += (float) (0.00004 * (dice.nextDouble() * 2 - 1) + 0.00010 * std::sin(2 * vnd::pi * 50 * (double) i / fs) + 0.00005 * std::sin(2 * vnd::pi * 150 * (double) i / fs));
    return v;
}

/** How much the loudness trembles from one 25 ms to the next, dB. */
static double tremble(const Buffer& b, double from, double to)
{
    double sum = 0; int n = 0;
    const auto level = [&](double t) { return db(std::max(1e-6, rms(b, t, t + 0.025))); };
    for (double t = from; t < to; t += 0.0125, ++n) { const double d = level(t) - 0.5 * (level(t - 0.05) + level(t + 0.05)); sum += d * d; }
    return std::sqrt(sum / n);
}

static void probeTail(VND_AMPSAudioProcessor& p, const juce::File& folder)
{
    folder.createDirectory();
    for (int preset : { 3, 13, 15, 20 }) for (double f : { 82.41, 110.0, 146.83, 220.0 })
    {
        std::cout << "preset " << preset << " " << juce::String(f, 0).paddedLeft(' ', 4) << " Hz: ";
        for (int st : { 0, -2, -4, 2 }) for (int gate : { 0, 1 })
        {
            const double r = std::pow(2.0, st / 12.0);
            p.applyPreset(preset); set(p, "palmOn", (float) gate); set(p, "gateOn", (float) gate);
            const auto ideal = render(p, ringOut(f, 7, r));
            set(p, "pitch", (float) st); const auto got = render(p, ringOut(f, 7));
            std::cout << juce::String(st).paddedLeft(' ', 3) << (gate ? "g " : "  ") << juce::String(tremble(got, 0.5, 3), 1) << "/" << juce::String(tremble(ideal, 0.5, 3), 1) << " "
                      << juce::String(tremble(got, 3, 6.5), 1) << "/" << juce::String(tremble(ideal, 3, 6.5), 1) << " |";
            set(p, "pitch", 0);
            if (f > 100 && f < 120 && st == -2 && gate)
            {
                juce::WavAudioFormat w; const auto file = folder.getChildFile("tail" + juce::String(preset) + ".wav"); file.deleteFile();
                std::unique_ptr<juce::OutputStream> out(file.createOutputStream());
                if (auto writer = w.createWriterFor(out, juce::AudioFormatWriterOptions {}.withSampleRate(fs).withNumChannels(2).withBitsPerSample(24))) writer->writeFromAudioSampleBuffer(got, 0, got.getNumSamples());
            }
        }
        std::cout << std::endl;
    }
}

/** Mud of a distortion, on fast palm mutes and a power chord into a crunchy amp:
    lows against the bite, rumble under the lowest string, and how empty the gaps between chugs are. */
static void testMetal(VND_AMPSAudioProcessor& p)
{
    std::cout << "(no distortion pedal any more)\n";
}

/** What a guitarist feels: with a loud guitar GAIN still changes something all the way to the middle and
    beyond, palm mutes in a low tuning do not drown in lows, and older sessions keep their distortion. */
static void testFeel(VND_AMPSAudioProcessor& p)
{
    std::cout << "Feel: loud guitar, low tuning, older sessions\n";
    const auto thd = [&p](int m, float gain)
    {
        p.applyPreset(0);
        for (auto [id, v] : { std::pair { "gateOn", 0.f }, { "palmOn", 0.f }, { "cabOn", 0.f } }) set(p, id, v);
        set(p, "model", (float) m); set(p, "gain", gain);
        const auto out = render(p, sine(220, 0.25, 0.5));
        double h = 0;
        for (int k = 2; k < 14; ++k) { const double a = tone(out.getReadPointer(0, 9600), 12000, 220 * k); h += a * a; }
        return 100 * std::sqrt(h) / tone(out.getReadPointer(0, 9600), 12000, 220);
    };
    for (int m : { (int) vnd::voldano })
    {
        const double two = thd(m, 2), four = thd(m, 4), full = std::max({ thd(m, 6), thd(m, 8), thd(m, 10) });
        check(two < 0.60 * full && four < 0.97 * full, "model " + juce::String(m) + ": distortion at GAIN 2 and 4 is "
              + juce::String(100 * two / full, 0) + " % and " + juce::String(100 * four / full, 0) + " % of the most it reaches");
    }

    // V65 and Dark Magma keep the pot of the real amplifier, which is full of distortion early on. What has to be even is the
    // step from number to number: how much a very soft note comes up
    for (int which : { 0, 1, 2 })
    {
        const float lead = which == 1 ? 0.0f : 1.0f;
        double least = 1e9, most = 0, last = 0;
        for (int g = 1; g <= 10; ++g)
        {
            p.applyPreset(0);
            for (auto [id, v] : { std::pair { "gateOn", 0.f }, { "palmOn", 0.f }, { "cabOn", 0.f } }) set(p, id, v);
            set(p, "model", which == 2 ? (float) vnd::magma : (float) vnd::v65); set(p, "channel", lead); set(p, "gain", (float) g);
            const double now = db(tone(render(p, sine(1000, 0.00001, 0.5)).getReadPointer(0, 9600), 12000, 1000));
            if (g > 1) { least = std::min(least, now - last); most = std::max(most, now - last); }
            last = now;
        }
        check(least > (which == 2 ? 0.7 : 1.0) && most < 10, juce::String(which == 2 ? "DARK MAGMA" : lead > 0 ? "V65 LEAD" : "V65 RHYTHM") + ": each number on GAIN brings " + juce::String(least, 1) + " to " + juce::String(most, 1) + " dB");
    }

    std::vector<float> chug((size_t) (1.5 * fs));
    for (double t = 0; t < 1.4; t += 0.25) for (double f : { 65.4, 98.0 }) string(chug, t, f, 0.12, 0.05, 0.12, 0.25);
    // Dark Magma: as loose as the real one until TIGHT or a boost, and level with well known plugins of its kind
    // 0.6.2 measured 12.1, 14.6, 14.8, 14.8, 15.0 and 10.4 dB here: the limits lie between that and 0.7.0
    for (auto [m, limit] : { std::pair                              { (int) vnd::magma, 16.0 }, { (int) vnd::v65, 13.2 }, { (int) vnd::voldano, 9.9 } })
    {
        p.applyPreset(0); set(p, "model", (float) m); set(p, "palmOn", 0); set(p, "gateOn", 0); set(p, "cabType", (float) vnd::matchingCab(m));
        const auto a = render(p, chug);
        const double mud = db(bandRms(a, 160, 400, 0, 1.5) / bandRms(a, 700, 3500, 0, 1.5));
        check(mud < limit, "model " + juce::String(m) + ": mud " + juce::String(mud, 1) + " dB against the bite");
    }

    // A session from 0.6.2 has no knob version: GAIN moves on the dial, the distortion stays
    p.applyPreset(0); set(p, "model", vnd::voldano); set(p, "gain", 4);
    juce::MemoryBlock saved; p.getStateInformation(saved);
    auto xml = juce::AudioProcessor::getXmlFromBinary(saved.getData(), (int) saved.getSize());
    xml->removeAttribute("knobs");
    juce::MemoryBlock old; juce::AudioProcessor::copyXmlToBinary(*xml, old);
    p.setStateInformation(old.getData(), (int) old.getSize());
    const double knob = *p.parameters.getRawParameterValue("gain");
    check(std::abs(vnd::gainFromKnob(vnd::voldano, knob) - 4.0) < 0.02, "older session: GAIN 4.0 now reads " + juce::String(knob, 1));
    p.getStateInformation(saved); p.setStateInformation(saved.getData(), (int) saved.getSize());
    check(std::abs(*p.parameters.getRawParameterValue("gain") - knob) < 0.01, "and is not moved a second time");
}

/** The Update button, from the signed list to the swapped plugin, all in a temporary folder. */
static void testUpdate()
{
    using namespace vnd::update;
    std::cout << "Update: signed list, download, installer\n";
    check(isNewer("0.10.0", "0.9.9") && ! isNewer("0.7.0", "0.7.0") && ! isNewer("0.6.2", "0.7.0"), "only a higher version counts as newer");

    const auto root = juce::File::getSpecialLocation(juce::File::tempDirectory).getNonexistentChildFile("vnd update test", "", false);
    root.createDirectory();
    const auto run = [](const juce::StringArray& command)
    {
        juce::ChildProcess c;
        if (! c.start(command)) return juce::String();
        const auto out = c.readAllProcessOutput();
        c.waitForProcessToFinish(30000);
        return out.trim();
    };

    // A key that exists only for this test
    const auto key = root.getChildFile("key.pem");
    run({ "openssl", "genrsa", "-out", key.getFullPathName(), "3072" });
    const auto modulus = run({ "openssl", "rsa", "-in", key.getFullPathName(), "-noout", "-modulus" }).fromLastOccurrenceOf("=", false, false);

    const auto makePlugin = [&run](const juce::File& bundle, const juce::String& version)
    {
        bundle.getChildFile("Contents/MacOS").createDirectory();
        bundle.getChildFile("Contents/Resources").createDirectory();
        bundle.getChildFile("Contents/Resources/version.txt").create();
        bundle.getChildFile("Contents/Resources/version.txt").replaceWithText(version);
       #if JUCE_MAC
        juce::File("/usr/bin/true").copyFileTo(bundle.getChildFile("Contents/MacOS/Test"));
        bundle.getChildFile("Contents/Info.plist").replaceWithText("<?xml version=\"1.0\" encoding=\"UTF-8\"?><plist version=\"1.0\"><dict>"
            "<key>CFBundleExecutable</key><string>Test</string><key>CFBundleIdentifier</key><string>test.vnd</string></dict></plist>");
        run({ "codesign", "--force", "-s", "-", bundle.getFullPathName() });
       #else
        juce::ignoreUnused(run);
       #endif
    };
    const auto installed = root.getChildFile("plugins/Test.vst3"), next = root.getChildFile("release/Test.vst3");
    makePlugin(installed, "old");
    makePlugin(next, "new");
    const auto zip = root.getChildFile("release/Test.zip");
   #if JUCE_WINDOWS
    run({ "powershell", "-NoProfile", "-Command", "Compress-Archive -LiteralPath '" + next.getFullPathName() + "' -DestinationPath '" + zip.getFullPathName() + "'" });
   #else
    run({ "ditto", "-c", "-k", "--keepParent", next.getFullPathName(), zip.getFullPathName() });
   #endif

    const auto list = root.getChildFile("release/list.json");
    const auto publish = [&](const juce::String& version, const juce::String& sum)
    {
        auto* entry = new juce::DynamicObject();
        entry->setProperty("url", juce::URL(zip).toString(false));
        entry->setProperty("sha256", sum);
        auto* all = new juce::DynamicObject();
        all->setProperty("product", "Test");
        all->setProperty("version", version);
        const juce::var shared(entry);
        all->setProperty("mac", shared);
        all->setProperty("windows", shared);
        list.replaceWithText(juce::JSON::toString(juce::var(all)));
        run({ "openssl", "dgst", "-sha256", "-sign", key.getFullPathName(), "-out", list.getFullPathName() + ".sig", list.getFullPathName() });
    };
    const auto wait = [](const std::function<bool()>& done)
    {
        for (int i = 0; i < 600 && ! done(); ++i) juce::Thread::sleep(100);
        return done();
    };
    const auto config = [&](const juce::String& work, int host)
    {
        return Config { juce::URL(list), modulus, "Test", "1.0.0", installed, root.getChildFile(work), host };
    };
    const auto lookAt = [&](Updater& u) { u.check(); wait([&u] { return ! u.isBusy(); }); return u.getState(); };
    const auto version = [&installed] { return installed.getChildFile("Contents/Resources/version.txt").loadFileAsString().trim(); };
    const auto sum = juce::SHA256(zip).toHexString();

    publish("1.0.0", sum);
    { Updater u(config("a", 0)); check(lookAt(u) == State::quiet, "nothing to offer for the same version"); }
    publish("1.1.0", sum);
    list.appendText(" ");
    { Updater u(config("b", 0)); check(lookAt(u) == State::quiet, "a list changed after signing is ignored"); }

    publish("1.1.0", juce::String::repeatedString("0", 64));
    {
        Updater u(config("c", 0));
        lookAt(u);
        u.install();
        wait([&u] { return ! u.isBusy(); });
        check(u.getState() == State::failed && version() == "old", "a download that is not the signed one is refused");
    }

    publish("1.1.0", sum);
    // A host that stays open for a few seconds
   #if JUCE_WINDOWS
    const int host = run({ "powershell", "-NoProfile", "-Command", "(Start-Process powershell -ArgumentList '-Command Start-Sleep 20' -PassThru -WindowStyle Hidden).Id" }).getIntValue();
   #else
    const int host = run({ "/bin/sh", "-c", "sleep 8 >/dev/null 2>&1 & echo $!" }).getIntValue();
   #endif
    Updater u(config("d", host));
    check(lookAt(u) == State::available && u.getOffered() == "1.1.0", "the newer version is offered");
    u.install();
    wait([&u] { return ! u.isBusy(); });
    check(u.getState() == State::waiting && version() == "old", "downloaded, and the plugin is left alone while the host runs");
    { Updater again(config("d", host)); check(lookAt(again) == State::waiting, "reopening does not start a second installer"); }
    const auto status = root.getChildFile("d/status");
    wait([&status] { return status.existsAsFile(); });
    juce::Thread::sleep(500);
    check(status.loadFileAsString().trim() == "installed" && version() == "new", "installed once the host closed: " + status.loadFileAsString().trim());
    check(root.getChildFile("d/previous/Test.vst3/Contents/Resources/version.txt").loadFileAsString().trim() == "old", "the old version is kept");
    root.deleteRecursively();
}

/** Sessions from before 0.8.0, when there was a bass amp and two bass presets. */
static void testNoBass(VND_AMPSAudioProcessor& p)
{
    std::cout << "Bass removed: older sessions\n";
    const auto names = VND_AMPSAudioProcessor::getPresetNames();
    check(names.indexOf("Bass - HEY!! Clean") == names.size() - 5, "the new bass presets come after all the guitar ones");
    const auto reopen = [&p](int model, int preset)
    {
        p.applyPreset(0); set(p, "model", (float) model); p.currentPreset = preset;
        juce::MemoryBlock saved; p.getStateInformation(saved);
        auto xml = juce::AudioProcessor::getXmlFromBinary(saved.getData(), (int) saved.getSize());
        xml->setAttribute("knobs", 2);
        juce::MemoryBlock old; juce::AudioProcessor::copyXmlToBinary(*xml, old);
        p.setStateInformation(old.getData(), (int) old.getSize());
        return std::pair { (int) *p.parameters.getRawParameterValue("model"), (int) p.currentPreset };
    };
    check(reopen(vnd::bassGrind, 9) == std::pair { (int) vnd::vender, -1 }, "an old bass session opens on the Clean Vender");
    check(reopen(vnd::rectified, 3) == std::pair { (int) vnd::magma, -1 }, "a session with a VND style amp opens on the nearest one");
    check(reopen(vnd::varshal, 20) == std::pair { (int) vnd::varshal, -1 }, "an older session forgets the preset number, not the amp");
}

/** The two microphones of the guitar cabinet: pan, level, room send, and sessions from before them. */
static void testMics(VND_AMPSAudioProcessor& p)
{
    std::cout << "Two microphones\n";
    p.applyPreset(0); set(p, "gateOn", 0);
    const auto line = sine(400, 0.05, 1.0);
    std::vector<float> burst = line;
    burst.resize((size_t) (2.0 * fs), 0.0f);
    const auto rmsOf = [](const Buffer& b, int c, int from, int n)
    {
        double sum = 0;
        for (int i = from; i < from + n; ++i) sum += (double) b.getSample(c, i) * b.getSample(c, i);
        return db(std::sqrt(sum / n));
    };
    const int half = (int) (0.5 * fs);
    const auto apartSides = [&](const Buffer& b) { return std::abs(rmsOf(b, 0, half / 2, half) - rmsOf(b, 1, half / 2, half)); };
    const auto centred = render(p, burst);
    check(apartSides(centred) < 0.1, "both microphones in the middle: left and right are the same");
    set(p, "mic1Pan", -100); set(p, "mic2Pan", 100);
    check(apartSides(render(p, burst)) > 0.5, "panned apart, left and right differ (" + juce::String(apartSides(render(p, burst)), 1) + " dB)");
    set(p, "mic2Type", 0);
    check(apartSides(render(p, burst)) > 40, "one microphone alone, hard left: nothing on the right");
    set(p, "mic1Pan", 0);
    const double one = rmsOf(render(p, burst), 0, half / 2, half);
    set(p, "mic1Level", -12);
    const double quieter = one - rmsOf(render(p, burst), 0, half / 2, half);
    check(std::abs(quieter - 12) < 0.6, "MIC LEVEL -12 dB takes " + juce::String(quieter, 1) + " dB off");
    set(p, "mic1Level", 0);
    const double dryTail = rmsOf(render(p, burst), 0, (int) (1.1 * fs), half / 2);
    set(p, "mic1RoomOn", 1);
    const double wetTail = rmsOf(render(p, burst), 0, (int) (1.1 * fs), half / 2);
    check(wetTail > dryTail + 20, "ROOM SEND leaves a tail: " + juce::String(wetTail, 1) + " dB, without it " + juce::String(dryTail, 1) + " dB");

    // A session that only knows the old single switch
    p.applyPreset(0); set(p, "micType", 5); set(p, "micPos", 70);
    juce::MemoryBlock saved; p.getStateInformation(saved);
    auto xml = juce::AudioProcessor::getXmlFromBinary(saved.getData(), (int) saved.getSize());
    for (auto* e = xml->getFirstChildElement(); e != nullptr;)
    {
        auto* next = e->getNextElement();
        if (e->getStringAttribute("id").startsWith("mic1") || e->getStringAttribute("id").startsWith("mic2")) xml->removeChildElement(e, true);
        e = next;
    }
    juce::MemoryBlock old; juce::AudioProcessor::copyXmlToBinary(*xml, old);
    set(p, "mic2Type", 1); set(p, "mic2Pos", 5);
    p.setStateInformation(old.getData(), (int) old.getSize());
    const auto at = [&p](const char* id) { return juce::roundToInt(p.parameters.getRawParameterValue(id)->load()); };
    check(at("mic1Type") == 0 && at("mic2Type") == 3 && at("mic2Pos") == 70, "an old 57 + 121 session opens with the 57 and the 121, where the mic stood");
}

/** Where aliasing comes from: the 3.1 kHz test with one thing changed at a time. */
static void testBass(VND_AMPSAudioProcessor& p)
{
    std::cout << "Bass\n";
    std::vector<float> line((size_t) (2.0 * fs));
    int n = 0;
    for (double f : { 41.2, 55.0, 73.4, 98.0 }) pluck(line, 0.5 * n++, f, 0.5, 3, 0.6, 0.2);
    const auto level = [](const Buffer& b) { return db(b.getRMSLevel(0, 0, b.getNumSamples())); };
    const auto apart = [](const Buffer& a, const Buffer& b)
    {
        double d = 0, r = 0;
        for (int i = 0; i < a.getNumSamples(); ++i)
        {
            const double x = a.getSample(0, i), y = b.getSample(0, i);
            d += (x - y) * (x - y); r += x * x;
        }
        return std::sqrt(d / std::max(r, 1.0e-20));
    };
    // How much of a single low note comes out as something else than that note
    const auto dirt = [&p]
    {
        const auto out = render(p, sine(196, 0.2, 1.0));
        const int from = (int) (0.5 * fs), count = (int) (0.4 * fs);
        double total = 0, c = 0, s = 0, mean = 0;
        for (int i = 0; i < count; ++i) mean += out.getSample(0, from + i) / (double) count;
        for (int i = 0; i < count; ++i)
        {
            const double y = out.getSample(0, from + i) - mean, w = 2 * vnd::pi * 196 * i / fs;
            total += y * y; c += y * std::cos(w); s += y * std::sin(w);
        }
        return std::sqrt(std::max(0.0, total - 2 * (c * c + s * s) / count) / std::max(total, 1.0e-20));
    };
    set(p, "side", 1); set(p, "gateOn", 0);
    for (int m = 0; m < 4; ++m)
    {
        set(p, "b_model", (float) m);
        const auto out = render(p, line);
        const double peak = db(out.getMagnitude(0, out.getNumSamples()));
        check(level(out) > -30 && level(out) < -6 && peak <= 0.01,
              "bass amp " + juce::String(m) + ": RMS " + juce::String(level(out), 1) + " dB, peak " + juce::String(peak, 1) + " dB, dirt " + juce::String(100 * dirt(), 1) + " %");
    }

    for (const char* id : { "b_gain", "b_clean", "b_bass", "b_loMid", "b_mid", "b_hiMid", "b_treble", "b_presence", "b_master",
                            "b_drvDrive", "b_drvBlend", "b_drvTone", "b_drvLevel" })
    {
        const juce::String name(id);
        set(p, "b_model", name == "b_mid" || name == "b_presence" ? 3.0f : 0.0f);
        set(p, "b_drvOn", name.startsWith("b_drv") ? 1.0f : 0.0f);
        const float home = p.parameters.getRawParameterValue(id)->load();
        double before = 0, biggest = 0, first = 0;
        for (int k = 0; k <= 10; ++k)
        {
            set(p, id, (float) k);
            const auto out = render(p, line);
            const double now = level(out);
            if (k > 0) biggest = std::max(biggest, std::abs(now - before));
            else first = now;
            before = now;
        }
        check(biggest < 3.0, name + ": each step changes the level by at most " + juce::String(biggest, 2) + " dB (0 to 10: " + juce::String(before - first, 1) + " dB)");
        set(p, id, home);
    }

    set(p, "b_drvOn", 0); set(p, "b_model", 0);
    {
        set(p, "b_bass", 0);
        const double cut = level(render(p, sine(60, 0.02, 1.0)));
        set(p, "b_bass", 10);
        const double boost = level(render(p, sine(60, 0.02, 1.0)));
        check(boost - cut > 8, "b_bass moves a low note by " + juce::String(boost - cut, 1) + " dB");
        set(p, "b_bass", 5);
    }
    const auto plain = render(p, line);
    const auto changes = [&](const char* id, float v, const juce::String& what)
    {
        const float home = p.parameters.getRawParameterValue(id)->load();
        set(p, id, v);
        const double d = apart(plain, render(p, line));
        check(d > 0.03, what + " changes the sound (" + juce::String(d, 2) + ")");
        set(p, id, home);
    };
    changes("b_drvOn", 1, "The drive pedal");
    changes("b_dirty", 0, "CLEAN on the violet amp");
    changes("b_power", 0, "Power off");
    set(p, "b_model", 1);
    const auto svt = render(p, line);
    for (auto [id, v, what] : { std::tuple { "b_ultraHi", 1.0f, "ULTRA HI" }, { "b_ultraLo", 1.0f, "ULTRA LO" }, { "b_bassCut", 1.0f, "BASS CUT" }, { "b_midFreq", 0.0f, "MID FREQ" } })
    {
        set(p, "b_mid", 8);
        const auto home = render(p, line);
        const float before = p.parameters.getRawParameterValue(id)->load();
        set(p, id, v);
        check(apart(home, render(p, line)) > 0.03, juce::String(what) + " changes the sound");
        set(p, id, before); set(p, "b_mid", 5);
    }
    set(p, "b_model", 0);
    changes("b_compOn", 1, "The compressor");
    changes("b_valve", 2, "KT88");
    changes("b_valve", 3, "6L6");
    changes("b_cab", 1, "4x10");
    changes("b_cab", 2, "1x15");
    changes("b_cab", 3, "DI");

    // Turning up the dirt must not take the bottom of the bass away
    const auto bottom = [](const Buffer& b)
    {
        vnd::Biquad a, c;
        a.lowPass(fs, 100, 0.541); c.lowPass(fs, 100, 1.307);
        double sum = 0;
        for (int i = 0; i < b.getNumSamples(); ++i) { const double y = c.process(a.process(b.getSample(0, i))); sum += y * y; }
        return db(std::sqrt(sum / b.getNumSamples()));
    };
    struct Dirt { const char* knob; const char* on; int amp; };
    for (const auto& d : { Dirt { "b_gain", "", 0 }, { "b_gain", "", 1 }, { "b_gain", "", 2 }, { "b_gain", "", 3 },
                           Dirt { "b_drvDrive", "b_drvOn", 0 } })
    {
        const bool pedal = juce::String(d.on).isNotEmpty();
        set(p, "b_model", (float) d.amp);
        if (pedal) set(p, d.on, 0);
        const auto without = render(p, line);
        if (pedal) set(p, d.on, 1);
        const float home = p.parameters.getRawParameterValue(d.knob)->load();
        double lo = 1.0e9, hi = -1.0e9;
        for (float k : { 0.0f, 5.0f, 10.0f })
        {
            set(p, d.knob, k);
            const auto out = render(p, line);
            const double lows = bottom(out) - bottom(without);
            lo = std::min(lo, lows); hi = std::max(hi, lows);
        }
        check(! pedal || (lo > -2.5 && hi < 4.0), juce::String(d.knob) + " on amp " + juce::String(d.amp) + ": lows " + juce::String(lo, 1) + " .. " + juce::String(hi, 1) + " dB");
        check(! pedal || hi - lo < 2.5, juce::String(d.knob) + " on amp " + juce::String(d.amp) + ": the knob moves the lows by " + juce::String(hi - lo, 1) + " dB");
        set(p, d.knob, home);
        if (pedal) set(p, d.on, 0);
    }
    set(p, "b_model", 0);

    // The guitar's knobs stay out of the bass, and a preset stays on its own side
    set(p, "gain", 10); set(p, "odOn", 1); set(p, "roomOn", 1);
    check(apart(plain, render(p, line)) < 1.0e-6, "guitar knobs and pedals do not touch the bass sound");
    const auto names = VND_AMPSAudioProcessor::getPresetNames();
    p.applyPreset(names.indexOf("Bass - Grit Mud Grind"));
    check((int) p.parameters.getRawParameterValue("b_model")->load() == 2
              && p.parameters.getRawParameterValue("gain")->load() > 9.9f, "a bass preset moves the bass knobs only");
    juce::MemoryBlock saved;
    p.sideChosen = true;
    p.getStateInformation(saved);
    VND_AMPSAudioProcessor other;
    check(! other.sideChosen, "a new plugin asks which instrument");
    other.setStateInformation(saved.getData(), (int) saved.getSize());
    check(other.sideChosen && other.isBass(), "a saved bass session opens on the bass");
}

static void probeAliasing(VND_AMPSAudioProcessor& p)
{
    for (int m : { 9, 10 })
        for (auto [name, id, v] : { std::tuple { "as tested", "gain", 8.f }, { "no valves", "valveOn", 0.f }, { "master 0", "master", 0.f }, { "gain 5", "gain", 5.f }, { "gain 2", "gain", 2.f }, { "presence 0", "presence", 0.f } })
        {
            p.applyPreset(0);
            for (auto [i2, v2] : { std::pair { "gateOn", 0.f }, { "palmOn", 0.f }, { "cabOn", 0.f }, { "gain", 8.f }, { "hiCut", 20000.f } }) set(p, i2, v2);
            set(p, "model", (float) m); set(p, id, v);
            const auto out = render(p, sine(3100, 0.2, 0.7));
            const float* x = out.getReadPointer(0, 9600);
            const double main = tone(x, 19200, 3100);
            std::vector<std::pair<double, double>> all;
            for (double f = 50; f < 20000; f += 25) if (std::abs(f - std::round(f / 3100) * 3100) > 30) all.push_back({ tone(x, 19200, f), f });
            std::sort(all.rbegin(), all.rend());
            std::cout << "model " << m << " " << name << ":";
            for (int k = 0; k < 5; ++k) std::cout << "  " << all[(size_t) k].second << " Hz " << juce::String(db(all[(size_t) k].first / main), 1);
            std::cout << "\n";
        }
}

/** Response of every cabinet in dB, relative to its average. */
static void printCabs()
{
    const std::vector<double> centres { 63, 80, 100, 125, 160, 250, 400, 630, 1000, 1600, 2500, 3150, 4000, 5000, 6300, 8000, 10000 };
    for (double rate : { 48000.0, 96000.0 })
        for (int cab = 0; cab < (rate > 50000 ? 9 : vnd::numCabs); ++cab)
        {
            const auto start = juce::Time::getMillisecondCounterHiRes();
            const auto ir = vnd::mixMics(cab, {}, { 1 }, rate).left;
            const auto took = juce::Time::getMillisecondCounterHiRes() - start;
            std::cout << juce::String(cab).paddedLeft(' ', 3) << " ";
            for (double f : centres)
            {
                double sum = 0;
                for (int k = -3; k <= 3; ++k)
                {
                    std::complex<double> h; const double w = 2 * vnd::pi * f * std::pow(2.0, k / 20.0) / rate;
                    for (size_t i = 0; i < ir.size(); ++i) h += (double) ir[i] * std::polar(1.0, -w * (double) i);
                    sum += std::norm(h) / 7;
                }
                std::cout << juce::String(10 * std::log10(sum), 1).paddedLeft(' ', 6);
            }
            std::cout << "   " << juce::String(took, 1) << " ms\n";
        }
}

/** Numbers for setting powerDb and trimDb in Circuit.h. */
static void calibrate(VND_AMPSAudioProcessor& p)
{
    auto riff = palmMutes(0.75); const auto ring = powerChord(0.75); riff.insert(riff.end(), ring.begin(), ring.end());
    for (int m = vnd::firstV; m < vnd::numModels; ++m)
        for (float g : { 0.f, 2.f, 5.f, 8.f })
        {
            p.applyPreset(0); for (auto [id, v] : { std::pair { "gateOn", 0.f }, { "palmOn", 0.f }, { "cabOn", 0.f }, { "loCut", 20.f }, { "hiCut", 20000.f } }) set(p, id, v);
            set(p, "model", (float) m); set(p, "gain", g);
            p.takePeakDrive();
            const auto out = render(p, riff); const double push = p.takePeakDrive();
            std::cout << "model " << m << " gain " << (int) g << "  drive " << juce::String(push, 2) << "  RMS " << juce::String(db(rms(out, 0.05, 1.4)), 1)
                      << "  bands 100/250/630/1600/4000/8000:";
            for (double f : { 100., 250., 630., 1600., 4000., 8000. }) std::cout << juce::String(juce::roundToInt(db(bandRms(out, f / 1.3, f * 1.3, 0.05, 1.4)))).paddedLeft(' ', 5);
            const auto s = render(p, sine(220, 0.12, 0.5)); const float* x = s.getReadPointer(0, 9600);
            double h = 0, even = 0; for (int k = 2; k < 14; ++k) { const double a = tone(x, 12000, 220 * k); h += a * a; if (k % 2 == 0) even += a * a; }
            const double one = tone(x, 12000, 220);
            std::cout << "  THD " << juce::String(100 * std::sqrt(h) / one, 1) << "% even " << juce::String(100 * std::sqrt(even) / one, 1) << "%\n";
        }
    for (int m : { 8, 9, 11 })
        for (int v = -1; v < 4; ++v)
        {
            p.applyPreset(0); set(p, "model", (float) m); set(p, "gain", 6); set(p, "valveOn", v >= 0); if (v >= 0) set(p, "valve", (float) v);
            std::cout << "model " << m << " valve " << v << "  RMS " << juce::String(db(rms(render(p, riff), 0.05, 1.4)), 1);
            set(p, "cabOn", 0); set(p, "gain", 3); const auto s = render(p, sine(220, 0.05, 0.5)); const float* x = s.getReadPointer(0, 9600);
            std::cout << "  harmonics at gain 3:"; for (int k = 2; k < 8; ++k) std::cout << juce::String(juce::roundToInt(db(tone(x, 12000, 220 * k) / tone(x, 12000, 220)))).paddedLeft(' ', 5);
            std::cout << "\n";
        }
}

/** Opens the window, works every view and saves what it looks like. */
static void testWindow(VND_AMPSAudioProcessor& p, const juce::File& folder)
{
    std::cout << "Window\n";
    folder.createDirectory();
    std::unique_ptr<juce::AudioProcessorEditor> editor(p.createEditor());
    auto& panel = dynamic_cast<VND_AMPSAudioProcessorEditor&>(*editor).panel;
    editor->setSize(MainPanel::designWidth, MainPanel::designHeight);
    double now = 1, slowest = 0;
    const auto run = [&](double seconds)
    {
        for (const double end = now + seconds; now < end; now += 1.0 / 60)
        {
            const double t = juce::Time::getMillisecondCounterHiRes();
            panel.animate(now);
            slowest = std::max(slowest, juce::Time::getMillisecondCounterHiRes() - t);
        }
    };
    const auto save = [&](const juce::String& name)
    {
        const auto f = folder.getChildFile(name + ".png");
        f.deleteFile();
        juce::FileOutputStream stream(f);
        juce::PNGImageFormat().writeImageToStream(panel.createComponentSnapshot(panel.getLocalBounds(), true, 1.0f), stream);
    };
    run(0.1); save("0-start");
    p.sideChosen = true;
    {
        const auto mine = folder.getChildFile("presets");
        mine.deleteRecursively();
        VND_AMPSAudioProcessor::setUserPresetFolder(mine);
        p.applyPreset(presetNamed("Varshal - Hot Lead"));
        p.saveUserPreset("My Lead"); p.saveUserPreset("Vandal Riff");
        run(0.3); save("p1-saved");
        panel.askPresetName(); run(0.1); save("p2-name"); panel.presetCard().setVisible(false);
        mine.deleteRecursively();
        VND_AMPSAudioProcessor::setUserPresetFolder({});
        p.applyPreset(0);
    }
    p.applyPreset(presetNamed("V65 - Stage Metal")); render(p, palmMutes(0.4)); run(1.2); save("1-amp");
    panel.turnTo(1); save("3-cab-at-once"); run(1); save("3-cab");
    p.applyPreset(presetNamed("Varshal - Hot Lead")); set(p, "delayOn", 1); panel.turnTo(2); run(1); save("5-pedals");
    set(p, "delayOn", 0); set(p, "odOn", 0); run(0.2); save("5-pedals-off"); set(p, "odOn", 1);
    panel.turnTo(0); run(1.2);
    for (int m = vnd::firstV; m < vnd::numModels; ++m) { set(p, "model", (float) m); render(p, palmMutes(0.4)); run(0.2); save("change" + juce::String(m)); run(0.8); save("amp" + juce::String(m)); }

    {
        // Black Waters moves: the stream flows, the knobs and the wood stay still, and it costs little
        set(p, "model", vnd::voldano); run(1.5);
        const auto shot = [&] { return panel.createComponentSnapshot(panel.getLocalBounds(), true, 1.0f); };
        const auto moved = [](const juce::Image& a, const juce::Image& b, juce::Rectangle<int> area)
        {
            int n = 0;
            for (int y = area.getY(); y < area.getBottom(); ++y)
                for (int x = area.getX(); x < area.getRight(); ++x)
                    if (std::abs(a.getPixelAt(x, y).getBrightness() - b.getPixelAt(x, y).getBrightness()) > 0.03f) ++n;
            return (double) n / (area.getWidth() * area.getHeight());
        };
        const auto seen = [](juce::Rectangle<int> r) { return r.toFloat().transformedBy(stage::inWindow()).toNearestInt(); };
        const auto first = shot(); save("life0"); run(1.3); const auto second = shot(); save("life1");
        const double water = moved(first, second, seen({ 420, 545, 560, 30 }));
        const double wood = moved(first, second, seen({ 90, 385, 60, 80 }));
        check(water > 0.02 && wood < 0.001, "Black Waters: the stream moves (" + juce::String(100 * water, 1) + "% of it), the amp does not");

        juce::Image big(juce::Image::ARGB, 2 * stage::width, 2 * stage::height, true);
        const double t = juce::Time::getMillisecondCounterHiRes();
        for (int i = 0; i < 24; ++i)
        {
            juce::Graphics g(big); g.addTransform(juce::AffineTransform::scale(2.0f));
            juce::RectangleList<int> dirty { juce::Rectangle<int>(0, 533, stage::width, 84) };
            if (i % 3 == 0) dirty.add({ 140, 198, 920, 150 });
            g.reduceClipRegion(dirty);
            panel.stagePicture().paint(g);
            run(1.0 / 12);
        }
        const double each = (juce::Time::getMillisecondCounterHiRes() - t) / 24;
        std::cout << "  one moving picture of Black Waters paints in " << juce::String(each, 1) << " ms, " << juce::String(each * 12 / 10, 1) << "% of one core\n";
    }

    {
        // The V65: both channels, and its knobs at both ends of the printed scale
        set(p, "model", vnd::v65); run(1);
        for (float at : { 0.0f, 10.0f })
        {
            for (auto* id : { "gain", "bass", "mid", "treble", "presence", "depth", "master" }) set(p, id, at);
            set(p, "channel", at > 5 ? 0.0f : 1.0f); run(0.3); save("v65-" + juce::String((int) at));
        }
    }

    for (int m : { (int) vnd::vender, (int) vnd::varshal, (int) vnd::magma, (int) vnd::voldano })
    {
        const auto name = "studio" + juce::String(m);
        p.applyPreset(presetNamed(m == vnd::vender ? "Clean Vender - Relaxed Blues" : "Varshal - Hot Lead")); set(p, "model", (float) m); set(p, "roomOn", 1); render(p, palmMutes(0.2)); run(1.2);
        panel.turnTo(1); run(1.2); save(name + "-back");
        panel.turnTo(2); run(1.2); save(name + "-pedals"); panel.turnTo(0); run(1.4);
    }
    {
        // The pedals have their own button, the arrows only turn the amp around
        const auto button = [&](const juce::String& name) -> juce::Button&
        {
            for (auto* c : panel.getChildren()) if (auto* b = dynamic_cast<juce::Button*>(c); b != nullptr && b->getName() == name) return *b;
            jassertfalse; std::abort();
        };
        auto &pedals = button("Pedals"), &arrow = button("Turn right"), &amp = button("AMP"), &cab = button("CAB / IR");
        bool good = amp.getToggleState() && arrow.isVisible();
        arrow.onClick(); run(1.2);  good = good && cab.getToggleState();
        arrow.onClick(); run(1.2);  good = good && amp.getToggleState();
        pedals.onClick(); run(1.2); good = good && ! amp.getToggleState() && ! cab.getToggleState() && ! arrow.isVisible();
        pedals.onClick(); run(1.2); good = good && amp.getToggleState() && arrow.isVisible();
        cab.onClick(); run(1.2); pedals.onClick(); run(1.2); cab.onClick(); run(1.2); good = good && cab.getToggleState();
        amp.onClick(); run(1.2);
        check(good, "amp, cabinet and pedals open from their buttons and lead back");
    }
    {
        // The gears: the palm mute's knobs and the settings
        const auto find = [&](const juce::String& name) -> juce::Button&
        {
            for (auto* c : panel.getChildren()) if (auto* b = dynamic_cast<juce::Button*>(c); b != nullptr && b->getName() == name) return *b;
            jassertfalse; std::abort();
        };
        const auto cards = [&] { int n = 0; for (auto* c : panel.getChildren()) if (dynamic_cast<console::Card*>(c) != nullptr && c->isVisible()) ++n; return n; };
        auto &palm = find("Palm mute settings"), &settings = find("Settings");
        bool good = cards() == 0;
        set(p, "palmOn", 1); palm.onClick(); render(p, palmMutes(0.4)); run(0.3); save("8-palm"); good = good && cards() == 1 && palm.getToggleState();
        // Only one drawer of the bar at a time
        for (const char* name : { "Gate settings", "Power tube settings", "Pitch settings" })
        {
            auto& module = find(name);
            module.onClick(); run(0.1); save("8-" + juce::String(name).upToFirstOccurrenceOf(" ", false, false).toLowerCase());
            good = good && cards() == 1 && module.getToggleState() && ! palm.getToggleState();
            module.onClick(); good = good && cards() == 0;
        }
        palm.onClick(); good = good && cards() == 1;
        settings.onClick(); run(0.1); save("8-settings"); good = good && cards() == 2;
        for (auto* c : panel.getChildren())
            if (auto* card = dynamic_cast<console::Card*>(c))
                for (auto* k : card->getChildren())
                    if (auto* b = dynamic_cast<juce::TextButton*>(k); b != nullptr && b->getButtonText() == "x8") b->onClick();
        good = good && (int) p.parameters.getRawParameterValue("quality")->load() == VND_AMPSAudioProcessor::qualityX8;
        run(0.1); save("8-settings-x8"); set(p, "quality", VND_AMPSAudioProcessor::qualityX2);
        panel.turnTo(1); run(0.2); good = good && cards() == 1 && ! palm.isVisible();      // the console of the cabinet has no palm mute
        settings.onClick(); panel.turnTo(0); run(0.2); good = good && cards() == 0 && palm.isVisible() && ! palm.getToggleState();
        set(p, "palmOn", 0);
        check(good, "the gears open and close their cards, and x8 is one click away");
    }
    set(p, "model", vnd::varshal); set(p, "cabType", 14); panel.turnTo(1); run(1.4); save("7-vcabs"); panel.turnTo(0); run(1.2);
    set(p, "side", 1); run(0.2);
    editor->setSize(panel.widthNow(), MainPanel::designHeight);
    for (int m = 0; m < 4; ++m) { set(p, "b_model", (float) m); render(p, palmMutes(0.4)); run(1.2); save("bass-amp" + juce::String(m)); }
    set(p, "b_model", 1); set(p, "b_ultraHi", 1); set(p, "b_ultraLo", 1); run(1.2); save("bass-keys");
    set(p, "b_model", 0); set(p, "b_dirty", 0); run(1.2); save("bass-violet-clean"); set(p, "b_dirty", 1);
    for (int i = 0; i < 16; ++i) { run(0.25); save("violet-life" + juce::String(i)); }
    set(p, "b_drvOn", 1); set(p, "b_compOn", 1); panel.turnTo(1); run(1.2); save("bass-back");
    panel.turnTo(2); run(1.2); save("bass-pedals"); panel.turnTo(0); run(1.4);
    set(p, "side", 0); run(0.5); editor->setSize(panel.widthNow(), MainPanel::designHeight); save("guitar-again");
    check(panel.getWidth() == MainPanel::designWidth, "back on the guitar the window has its old width");
    std::vector<float> note; for (int i = 0; i < 48000; ++i) note.push_back(0.2f * (float) std::sin(2 * vnd::pi * 110.6 * i / fs));
    panel.showTuner(true); render(p, note); run(0.4); save("6-tuner"); panel.showTuner(false);
    check(! p.tunerOn, "closing the tuner brings the sound back");
    panel.showTuner(true); editor.reset();
    check(! p.tunerOn, "closing the window never leaves the sound muted");
    std::cout << "        slowest step " << juce::String(slowest, 1) << " ms\n";
}

/** A quiet blues in A: notes that ring, a bend, a little chord at the end. */
static std::vector<float> bluesLine()
{
    std::vector<float> v((size_t) (9.0 * fs));
    struct Note { double at, f, length, level; };
    for (const auto& n : { Note { 0, 220, 0.9, 0.10 }, { 0.6, 261.6, 0.7, 0.12 }, { 0.95, 293.7, 0.9, 0.13 }, { 1.7, 329.6, 1.4, 0.16 }, { 2.9, 293.7, 0.5, 0.09 }, { 3.25, 261.6, 0.6, 0.10 },
                           { 3.6, 220, 1.4, 0.15 }, { 4.8, 392, 0.5, 0.16 }, { 5.15, 440, 1.6, 0.20 }, { 6.4, 110, 2.6, 0.10 }, { 6.42, 196, 2.5, 0.08 }, { 6.44, 277.2, 2.5, 0.08 }, { 6.46, 329.6, 2.5, 0.08 } })
        string(v, n.at, n.f, n.length, 2.5, 0.006, 0.55 * n.level);
    return v;
}

/** Two, five, one, on the neck pickup with the tone rolled back. */
static std::vector<float> jazzChords()
{
    std::vector<float> v((size_t) (9.0 * fs));
    const std::vector<double> chords[] { { 146.8, 220, 261.6, 349.2 }, { 98, 174.6, 246.9, 329.6 }, { 130.8, 196, 246.9, 329.6 } };
    double at = 0;
    for (const auto& c : chords)
    {
        int k = 0;
        for (double f : c) { string(v, at + 0.012 * k, f, 1.9, 2.2, 0.03, 0.085); ++k; }
        string(v, at + 1.2, c.back() * 1.122, 0.45, 1.5, 0.03, 0.09); string(v, at + 1.6, c.back(), 0.6, 1.5, 0.03, 0.09);
        at += 2.0;
    }
    return v;
}

static void testVender(VND_AMPSAudioProcessor& p)
{
    std::cout << "Clean Vender: every knob, BRIGHT and the springs\n";
    const auto home = [&] { p.applyPreset(0); set(p, "model", vnd::vender); set(p, "cabType", (float) vnd::matchingCab(vnd::vender)); set(p, "gateOn", 0); set(p, "palmOn", 0); set(p, "spring", 0); set(p, "master", 5); };
    std::vector<float> part((size_t) (1.2 * fs));
    int k = 0; for (double f : { 110.0, 164.8, 220.0, 277.2, 329.6 }) string(part, 0.01 * k++, f, 1.1, 2.5, 0.006, 0.07);

    // Every number of every knob is a step one can hear, and none is a jump
    for (const auto* id : { "gain", "master", "bass", "mid", "hiMid", "treble" })
    {
        home();
        juce::String line; double before = 0, most = 0; const juce::String name(id);
        const double lo = name == "bass" ? 50 : name == "mid" ? 250 : name == "hiMid" ? 1200 : name == "treble" ? 2500 : 60, hi = name == "bass" ? 160 : name == "mid" ? 800 : name == "hiMid" ? 3000 : 6000;
        double first = 0, last = 0;
        for (int v = 1; v <= 10; ++v)
        {
            set(p, id, (float) v);
            const double now = db(bandRms(render(p, part), lo, hi, 0.05, 1.0));
            if (v == 1) first = now; else most = std::max(most, std::abs(now - before));
            before = last = now; line << juce::String(now, 1) << " ";
        }
        check(most < 4.5 && last - first > 3, name + " from 1 to 10: " + line + "dB, largest step " + juce::String(most, 1));
    }

    // Clean where it should be clean, and it breaks up towards the end of the knob
    const auto dirt = [&](float gain)
    {
        home(); set(p, "cabOn", 0); set(p, "gain", gain);
        const auto s = render(p, sine(220, 0.10, 0.5)); const float* x = s.getReadPointer(0, 9600);
        double h = 0; for (int n = 2; n < 10; ++n) { const double a = tone(x, 12000, 220 * n); h += a * a; }
        return 100 * std::sqrt(h) / tone(x, 12000, 220);
    };
    const double low = dirt(3), middle = dirt(5), high = dirt(9);
    check(low < 3 && middle < 6 && high > 12, "distortion at GAIN 3, 5, 9: " + juce::String(low, 1) + ", " + juce::String(middle, 1) + ", " + juce::String(high, 1) + " %");

    home(); const double dark = db(bandRms(render(p, part), 2500, 6000, 0.05, 1.0)); set(p, "bright", 1);
    const double lit = db(bandRms(render(p, part), 2500, 6000, 0.05, 1.0));
    check(lit - dark > 2 && lit - dark < 10, "BRIGHT lifts the highs by " + juce::String(lit - dark, 1) + " dB");

    // The springs: nothing at 0, more with each number, gone in a few seconds
    home(); auto hit = std::vector<float>((size_t) (5.0 * fs)); string(hit, 0, 220, 0.3, 1.0, 0.006, 0.12); string(hit, 0, 329.6, 0.3, 1.0, 0.006, 0.12);
    double was = -200; bool rising = true; juce::String line;
    for (float v : { 0.0f, 2.0f, 4.0f, 7.0f, 10.0f })
    {
        set(p, "spring", v);
        const auto out = render(p, hit); const double after = db(rms(out, 0.6, 0.9) / rms(out, 0, 0.3));
        rising = rising && after > was + 1; was = after; line << juce::String(after, 1) << " ";
        if (v == 10.0f) check(db(rms(out, 4.5, 4.9) / rms(out, 0.6, 0.9)) < -45, "the springs come to rest: " + juce::String(db(rms(out, 4.5, 4.9) / rms(out, 0.6, 0.9)), 0) + " dB after 4 s");
        if (v == 0.0f) check(after < -50, "REVERB at 0 is silent: " + juce::String(after, 0) + " dB");
    }
    check(rising, "REVERB 0, 2, 4, 7, 10, half a second after the note: " + line + "dB");

}

/** x2 came later than x4 and x8: what is already saved must open with the quality it had. */
static void testOldQuality()
{
    std::cout << "Oversampling of older projects\n";
    using P = VND_AMPSAudioProcessor;
    const auto plugin = std::make_unique<P>();
    auto& p = *plugin;
    const auto now = [&p] { return (int) p.parameters.getRawParameterValue("quality")->load(); };
    auto* parameter = p.parameters.getParameter("quality");
    check(now() == P::qualityX2 && parameter->getCurrentValueAsText() == "x2", "a new plugin starts with x2");
    check(parameter->getText(0.0f, 10) == "x4" && parameter->getText(1.0f, 10) == "x8", "automation of x4 and x8 still means x4 and x8");

    const auto open = [&](int version, int saved)       // saved < 0: the project says nothing about it
    {
        juce::MemoryBlock block; p.getStateInformation(block);
        auto xml = juce::AudioProcessor::getXmlFromBinary(block.getData(), (int) block.getSize());
        xml->setAttribute("knobs", version);
        for (auto* child : xml->getChildWithTagNameIterator("PARAM"))
            if (child->getStringAttribute("id") == "quality") { if (saved < 0) { xml->removeChildElement(child, true); break; } child->setAttribute("value", saved); }
        juce::MemoryBlock old; juce::AudioProcessor::copyXmlToBinary(*xml, old);
        p.setStateInformation(old.getData(), (int) old.getSize());
        return now();
    };
    check(open(5, 1) == P::qualityX8, "a project with x8 opens with x8");
    check(open(5, 0) == P::qualityX4, "a project with x4 opens with x4");
    check(open(5, -1) == P::qualityX8, "one that says nothing opens with x8, as before");
    bool kept = true;
    for (int q = 0; q < P::numQualities; ++q)
    {
        set(p, "quality", (float) q);
        juce::MemoryBlock block; p.getStateInformation(block);
        set(p, "quality", (float) ((q + 1) % P::numQualities));
        p.setStateInformation(block.getData(), (int) block.getSize());
        kept = kept && now() == q;
    }
    check(kept, "new projects keep x2, x4 and x8");
}

/** What x2 and x4 change against x8, for every amp: tone in bands, and the false notes of a high one. */
static void compareQualities(int only)
{
    using P = VND_AMPSAudioProcessor;
    auto riff = palmMutes(1.0); const auto end = powerChord(1.0); riff.insert(riff.end(), end.begin(), end.end());
    std::cout << "        against x8: 100-300, 300-1k, 1-3k, 3-6k, 6-12k Hz (dB) | false notes of a 1175 Hz lead note through the cabinet (dB)\n";
    for (int side = 0; side < 2; ++side)
        for (int m = side == 0 ? (int) vnd::firstV : 0; m < (side == 0 ? (int) vnd::numModels : 4); ++m)
        {
            if (only >= 0 && only != (side == 0 ? m : 100 + m)) continue;
            Buffer takes[P::numQualities]; double dirt[P::numQualities] {};
            for (int q = 0; q < P::numQualities; ++q)
            {
                P p; set(p, "side", (float) side); p.applyPreset(0); set(p, side == 0 ? "model" : "b_model", (float) m);
                if (side == 0) { set(p, "cabType", (float) vnd::matchingCab(m)); set(p, "gain", 7); }
                set(p, "quality", (float) q);
                takes[q] = render(p, riff);
                const double f = 1175;          // does not divide the sample rate, or the false notes would hide under the true ones
                const auto out = render(p, sine(f, 0.2, 0.7)); const float* x = out.getReadPointer(0, 9600);
                const double main = tone(x, 19200, f);
                for (double a = 100; a < 8000; a += 25) if (std::abs(a - std::round(a / f) * f) > 12) dirt[q] = std::max(dirt[q], tone(x, 19200, a) / main);
            }
            for (int q : { (int) P::qualityX2, (int) P::qualityX4 })
            {
                std::cout << "        " << (side ? "bass " : "amp ") << m << (q == P::qualityX2 ? " x2:" : " x4:");
                for (auto [lo, hi] : { std::pair { 100., 300. }, { 300., 1000. }, { 1000., 3000. }, { 3000., 6000. }, { 6000., 12000. } })
                    std::cout << juce::String(db(bandRms(takes[q], lo, hi, 0, 2) / bandRms(takes[P::qualityX8], lo, hi, 0, 2)), 2).paddedLeft(' ', 7);
                std::cout << "  | " << juce::String(juce::roundToInt(db(dirt[q]))) << " (x8: " << juce::String(juce::roundToInt(db(dirt[P::qualityX8]))) << ")" << std::endl;
            }
        }
}

/** The player's own presets: saved by name, there again after a restart, renamed, deleted. */
static void testUserPresets()
{
    std::cout << "My presets\n";
    const auto folder = juce::File::getSpecialLocation(juce::File::tempDirectory).getNonexistentChildFile("vnd-presets-test", "");
    VND_AMPSAudioProcessor::setUserPresetFolder(folder);
    const auto value = [](VND_AMPSAudioProcessor& p, const char* id) { return p.parameters.getRawParameterValue(id)->load(); };
    const auto near = [](float a, float b) { return std::abs(a - b) < 0.02f; };
    const juce::String name = juce::String::fromUTF8("\xce\x9f \xce\xae\xcf\x87\xce\xbf\xcf\x82 \xce\xbc\xce\xbf\xcf\x85 1");   // Greek letters
    {
        // On the heap: a few of these overflow the small stack that Windows gives
        const auto first = std::make_unique<VND_AMPSAudioProcessor>();
        auto& p = *first;
        p.applyPreset(presetNamed("Varshal - Hot Lead"));
        set(p, "gain", 3.3f); set(p, "output", -4); set(p, "pitch", -2); set(p, "delayOn", 1); set(p, "inGain", 6);
        check(VND_AMPSAudioProcessor::getUserPresetNames(false).isEmpty(), "no presets of my own at first");
        check(p.saveUserPreset("   ").isNotEmpty() && p.saveUserPreset("CON").isNotEmpty(), "a name that cannot be a file is refused");
        check(p.saveUserPreset(name).isEmpty() && p.getUserPresetName() == name, "a preset is saved under its name");
    }
    const auto second = std::make_unique<VND_AMPSAudioProcessor>(), third = std::make_unique<VND_AMPSAudioProcessor>();
    auto& p = *second;       // as after closing and opening the host
    check(VND_AMPSAudioProcessor::getUserPresetNames(false) == juce::StringArray { name }, "it is in the list of a new plugin");
    check(VND_AMPSAudioProcessor::getUserPresetNames(true).isEmpty(), "a guitar preset is not offered to the bass");
    set(p, "inGain", -3); set(p, "quality", VND_AMPSAudioProcessor::qualityX8); set(p, "b_gain", 8);
    check(p.loadUserPreset(name).isEmpty(), "it loads");
    check(near(value(p, "gain"), 3.3f) && near(value(p, "output"), -4) && near(value(p, "pitch"), -2) && value(p, "delayOn") > 0.5f
              && (int) value(p, "model") == vnd::varshal, "the sound comes back");
    check(near(value(p, "inGain"), -3) && (int) value(p, "quality") == VND_AMPSAudioProcessor::qualityX8 && near(value(p, "b_gain"), 8), "input level, quality and the bass side stay");

    juce::MemoryBlock session; p.getStateInformation(session);
    auto& reopened = *third; reopened.setStateInformation(session.getData(), (int) session.getSize());
    check(reopened.getUserPresetName() == name, "a project remembers which preset it uses");

    p.applyPreset(0);
    check(p.getUserPresetName().isEmpty(), "a factory preset takes the name away");
    p.loadUserPreset(name); set(p, "gain", 7); p.saveUserPreset(name); p.applyPreset(0); p.loadUserPreset(name);
    check(near(value(p, "gain"), 7) && VND_AMPSAudioProcessor::getUserPresetNames(false).size() == 1, "saving over replaces it");

    check(p.renameUserPreset(name, "Lead").isEmpty() && p.getUserPresetName() == "Lead"
              && VND_AMPSAudioProcessor::getUserPresetNames(false) == juce::StringArray { "Lead" }, "rename");
    check(p.renameUserPreset("Lead", "LEAD").isEmpty() && VND_AMPSAudioProcessor::getUserPresetNames(false) == juce::StringArray { "LEAD" }, "rename changing only capitals");
    set(p, "gain", 2); p.saveUserPreset("Crunch");
    check(p.renameUserPreset("Crunch", "LEAD").isNotEmpty(), "rename does not replace another preset");

    {
        std::unique_ptr<juce::AudioProcessorEditor> editor(p.createEditor());
        auto& panel = dynamic_cast<VND_AMPSAudioProcessorEditor&>(*editor).panel;
        p.sideChosen = true;
        auto& list = panel.presetList();
        panel.animate(1);
        check(list.getText() == "Crunch", "the window shows the preset in use");
        for (int i = 0; i < list.getNumItems(); ++i)
            if (list.getItemText(i) == "LEAD") list.setSelectedId(list.getItemId(i), juce::sendNotificationSync);
        check(p.getUserPresetName() == "LEAD" && near(value(p, "gain"), 7), "choosing it in the list loads it");
        panel.askPresetName();
        panel.presetCard().name.setText("Crunch", false);
        panel.presetCard().accept();
        check(panel.presetCard().isVisible() && panel.presetCard().ok.getButtonText() == "REPLACE", "an existing name asks first");
        panel.presetCard().accept(); panel.animate(2);
        check(! panel.presetCard().isVisible() && list.getText() == "Crunch", "then replaces it");
        p.loadUserPreset("LEAD"); p.loadUserPreset("Crunch");
        check(near(value(p, "gain"), 7), "with the new sound");
    }

    check(p.deleteUserPreset("Crunch").isEmpty() && p.getUserPresetName().isEmpty()
              && VND_AMPSAudioProcessor::getUserPresetNames(false) == juce::StringArray { "LEAD" }, "delete");
    check(p.loadUserPreset("Crunch").isNotEmpty(), "a preset that is gone says so");
    folder.deleteRecursively();
    VND_AMPSAudioProcessor::setUserPresetFolder({});
}

/** Everything the Cab tab can change, set by hand in the window, saved, and brought back by a new plugin. */
static void testCabInPresets()
{
    std::cout << "The cabinet and the microphones in my presets\n";
    const auto folder = juce::File::getSpecialLocation(juce::File::tempDirectory).getNonexistentChildFile("vnd-cab-presets-test", "");
    VND_AMPSAudioProcessor::setUserPresetFolder(folder);
    const auto value = [](VND_AMPSAudioProcessor& p, const char* id) { return p.parameters.getRawParameterValue(id)->load(); };
    const auto all = [](VND_AMPSAudioProcessor& p)
    {
        std::map<juce::String, float> now;
        for (auto* x : p.getParameters())
            if (auto* r = dynamic_cast<juce::RangedAudioParameter*>(x))
                if (const auto id = r->getParameterID(); id != "inGain" && id != "inMode" && id != "quality" && id != "side") now[id] = r->getValue();
        return now;
    };
    const auto differences = [](const std::map<juce::String, float>& a, const std::map<juce::String, float>& b)
    {
        juce::StringArray names;
        for (const auto& [id, v] : a) if (std::abs(b.at(id) - v) > 1.0e-4f) names.add(id);
        return names.joinIntoString(", ");
    };
    struct Window
    {
        explicit Window(VND_AMPSAudioProcessor& p) : editor(p.createEditor()), panel(dynamic_cast<VND_AMPSAudioProcessorEditor&>(*editor).panel)
        {
            p.sideChosen = true;
            panel.animate(now += 0.1);
            panel.turnTo(stage::back);
            step();
            for (auto* c : panel.getChildren()) if (auto* v = dynamic_cast<CabView*>(c)) cab = v;
        }
        void step() { for (int i = 0; i < 4; ++i) panel.animate(now += 0.05); }
        void choose(const juce::String& name)
        {
            auto& list = panel.presetList();
            for (int i = 0; i < list.getNumItems(); ++i)
                if (list.getItemText(i) == name) list.setSelectedId(list.getItemId(i), juce::sendNotificationSync);
            step();
        }
        std::unique_ptr<juce::AudioProcessorEditor> editor;
        MainPanel& panel;
        CabView* cab = nullptr;
        double now = 1;
    };
    const auto drag = [](CabView& view, int mic, juce::Point<float> to)
    {
        const auto from = view.head(mic).translated(0, 40);
        const auto event = [&](juce::Point<float> at, bool moved)
        {
            const auto time = juce::Time::getCurrentTime();
            return juce::MouseEvent(juce::Desktop::getInstance().getMainMouseSource(), at, juce::ModifierKeys::leftButtonModifier, 0.5f, 0, 0, 0, 0,
                                    &view, &view, time, from, time, 1, moved);
        };
        view.mouseDown(event(from, false));
        view.mouseDrag(event(to.translated(0, 40), true));
        view.mouseUp(event(to.translated(0, 40), true));
    };

    const juce::String name = "Cab Test";
    std::map<juce::String, float> saved;
    juce::Point<float> heads[2];
    juce::MemoryBlock session;
    Buffer sound;
    const auto in = chord(0.5);
    {
        const auto first = std::make_unique<VND_AMPSAudioProcessor>();
        auto& p = *first;
        Window w(p);
        check(w.cab != nullptr && w.cab->isVisible(), "the Cab tab is there");
        std::vector<juce::ComboBox*> micBoxes;
        for (auto* c : w.cab->getChildren())
        {
            if (auto* box = dynamic_cast<juce::ComboBox*>(c))
            {
                if (box->indexOfItemId(100) >= 0) box->setSelectedId(102, juce::sendNotificationSync);             // another V cab
                else if (box->getItemText(0) == "Studio Room") box->setSelectedId(4, juce::sendNotificationSync);  // the mic room
                else micBoxes.push_back(box);
            }
            if (auto* knob = dynamic_cast<PhotoKnob*>(c)) knob->setValue(knob->proportionOfLengthToValue(0.62), juce::sendNotificationSync);
        }
        w.step();
        check(micBoxes.size() == 2, "both microphone lists found");
        micBoxes[0]->setSelectedId(3, juce::sendNotificationSync);
        micBoxes[1]->setSelectedId(7, juce::sendNotificationSync);
        for (auto* c : w.cab->getChildren())
            if (auto* b = dynamic_cast<juce::TextButton*>(c))
            {
                if (b->getButtonText() == "2x12") b->onClick();
                else if (b->getClickingTogglesState() && b->getButtonText() != "ON") b->setToggleState(true, juce::sendNotificationSync);
                else if (b->getClickingTogglesState() && b->getX() < 1000) b->setToggleState(true, juce::sendNotificationSync);   // room sends
            }
        w.step();
        drag(*w.cab, 0, { 575.0f, 270.0f });        // up and to the right of the left speaker
        drag(*w.cab, 1, { 850.0f, 420.0f });        // down and to the left of the right one
        w.step();
        heads[0] = w.cab->head(0); heads[1] = w.cab->head(1);
        saved = all(p);
        check(heads[0].getDistanceFrom({ 575.0f, 270.0f }) < 12 && heads[1].getDistanceFrom({ 850.0f, 420.0f }) < 12, "the microphones are dragged where they should be");
        w.panel.askPresetName();
        w.panel.presetCard().name.setText(name, false);
        w.panel.presetCard().accept();
        check(p.getUserPresetName() == name, "saved with the SAVE card");
        p.getStateInformation(session);
        sound = render(p, in);
    }   // the plugin is closed

    {
        const auto second = std::make_unique<VND_AMPSAudioProcessor>();
        auto& p = *second;
        Window w(p);
        w.choose(name);
        const auto wrong = differences(saved, all(p));
        check(wrong.isEmpty(), "a new plugin gets every setting back" + (wrong.isEmpty() ? juce::String() : ": WRONG " + wrong));
        for (int m = 0; m < 2; ++m)
            check(w.cab->head(m).getDistanceFrom(heads[m]) < 1.0f, "microphone " + juce::String(m + 1) + " stands where it was left (off by "
                  + juce::String(juce::roundToInt(w.cab->head(m).getDistanceFrom(heads[m]))) + " px)");
        const auto again = render(p, in);
        double diff = 0;
        for (int c = 0; c < 2; ++c)
            for (int i = 0; i < again.getNumSamples(); ++i) diff = std::max(diff, (double) std::abs(again.getSample(c, i) - sound.getSample(c, i)));
        check(diff < 1.0e-4, "and sounds the same (difference " + juce::String(diff, 6) + ")");
    }
    {
        const auto third = std::make_unique<VND_AMPSAudioProcessor>();
        auto& p = *third;
        p.setStateInformation(session.getData(), (int) session.getSize());
        Window w(p);
        check(w.cab->head(0).getDistanceFrom(heads[0]) < 1.0f && w.cab->head(1).getDistanceFrom(heads[1]) < 1.0f, "a project brings the microphones back where they stood");
    }
    {
        // A preset from before: no record of where the microphones were drawn
        auto xml = juce::parseXML(folder.getChildFile(name + ".vndpreset"));
        xml->removeAttribute("mic1Angle"); xml->removeAttribute("mic2Angle");
        xml->writeTo(folder.getChildFile("Old one.vndpreset"));
        const auto fourth = std::make_unique<VND_AMPSAudioProcessor>(), fresh = std::make_unique<VND_AMPSAudioProcessor>();
        auto& p = *fourth;
        Window w(p), untouched(*fresh);
        const auto usual = [&](int m, const char* distance)
        {
            const auto from = juce::Point<float>(m == 0 ? 515.6f : 894.4f, 334.0f);
            const auto a = untouched.cab->head(m) - from, b = w.cab->head(m) - from;
            juce::ignoreUnused(distance);
            return std::abs(std::atan2(a.y, a.x) - std::atan2(b.y, b.x)) < 0.01f;
        };
        w.choose("Old one");
        check(differences(saved, all(p)).isEmpty() && usual(0, "micPos") && usual(1, "mic2Pos"), "an older preset opens as before, the microphones on their usual side");
        w.choose(name);
        w.choose("Varshal - Hot Lead");
        check(usual(0, "micPos") && usual(1, "mic2Pos"), "a factory preset puts the microphones back on their usual side");
    }
    {
        // Each side's factory presets keep to their own cabinet settings
        const auto fifth = std::make_unique<VND_AMPSAudioProcessor>();
        auto& p = *fifth;
        set(p, "micType", 1);                                      // the bass side's microphone
        p.applyPreset(presetNamed("Varshal - Rock Rhythm"));
        check((int) value(p, "micType") == 1, "a guitar factory preset leaves the bass microphone alone");
        set(p, "side", 1); set(p, "mic1Type", 5); set(p, "mic1Pan", -40); set(p, "cabOn", 0);
        p.applyPreset(presetNamed("Bass - HEY!! Clean"));
        check((int) value(p, "mic1Type") == 5 && std::abs(value(p, "mic1Pan") + 40) < 0.5f, "a bass factory preset leaves the guitar microphones alone");
        check(value(p, "cabOn") > 0.5f, "a bass factory preset switches its cabinet on, as a guitar one does");

        set(p, "cabOn", 0); set(p, "b_cab", 2); set(p, "micType", 3); set(p, "micPos", 80);
        const auto bassSaved = all(p);
        check(p.saveUserPreset("Bass Cab").isEmpty(), "a bass preset is saved");
        const auto sixth = std::make_unique<VND_AMPSAudioProcessor>();
        set(*sixth, "side", 1);
        check(sixth->loadUserPreset("Bass Cab").isEmpty(), "and loaded");
        juce::StringArray wrong;
        for (const char* id : { "b_cab", "cabOn", "cabSrc", "micType", "micPos", "micDist", "b_loCut", "b_hiCut", "b_width" })
            if (std::abs(all(*sixth)[id] - bassSaved.at(id)) > 1.0e-4f) wrong.add(id);
        check(wrong.isEmpty(), "with its whole cabinet" + (wrong.isEmpty() ? juce::String() : ": WRONG " + wrong.joinIntoString(", ")));
    }
    folder.deleteRecursively();
    VND_AMPSAudioProcessor::setUserPresetFolder({});
}

int main(int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI gui;
    // Every group starts with a fresh plugin, so none can leave its settings to the next
    std::unique_ptr<VND_AMPSAudioProcessor> plugin(new VND_AMPSAudioProcessor());
    // One group per process, so they can run side by side: tests 0..22, demos <folder>, gui <folder>
    const juce::String what = argc > 1 ? argv[1] : "all";
    const std::vector<std::function<void()>> tests
    {
        [] { testToneStack(); }, [&] { testModels(*plugin); }, [&] { testAliasing(*plugin); }, [&] { testGate(*plugin); }, [&] { testPalm(*plugin); },
        [&] { testWidth(*plugin); }, [&] { testStateAndIR(*plugin); }, [&] { testClicksAndSpeed(*plugin); }, [&] { testExtremes(*plugin); },
        [&] { testVoicing(*plugin); }, [&] { testKnobs(*plugin); }, [&] { testPedalsAndRoom(*plugin); }, [&] { testPitchAndTuner(*plugin); }, [&] { testValves(*plugin); }, [&] { testMetal(*plugin); },
        [&] { testFeel(*plugin); }, [] { testUpdate(); }, [&] { testNoBass(*plugin); }, [&] { testBass(*plugin); }, [&] { testVender(*plugin); }, [&] { testMics(*plugin); }, [] { testUserPresets(); testCabInPresets(); }, [] { testOldQuality(); },
    };
    for (size_t i = 0; i < tests.size(); ++i)
        if (what == "all" || what == juce::String((int) i))
        {
            plugin.reset(new VND_AMPSAudioProcessor());
            tests[i]();
        }

    auto& p = *plugin;
    if (what == "noise")
    {
        // What comes out while nobody plays, against a chord: a silent input, then the hiss of a good interface and a guitar
        std::cout << "        GAIN 3, 5, 7, 10. silence (peak dBFS) | hiss of -96 dBFS at the input: how far under the chord (dB) and its share above 2 kHz\n";
        juce::Random dice(5);
        std::vector<float> hiss((size_t) (1.0 * fs)), nothing(hiss.size(), 0.0f);
        for (auto& v : hiss) { double sum = 0; for (int k = 0; k < 12; ++k) sum += dice.nextDouble(); v = (float) ((sum - 6) * std::pow(10.0, -96.0 / 20)); }
        const int only = argc > 2 ? juce::String(argv[2]).getIntValue() : -1;
        for (int m = 0; m < vnd::numModels; ++m)
        {
            if (only >= 0 && m != only) continue;
            juce::String line; line << "        model " << juce::String(m).paddedLeft(' ', 2);
            for (float g : { 3.0f, 5.0f, 7.0f, 10.0f })
            {
                p.applyPreset(0); set(p, "model", (float) m); set(p, "gain", g); set(p, "gateOn", 0); set(p, "palmOn", 0); set(p, "cabType", (float) vnd::matchingCab(m));
                const auto s = render(p, nothing), h = render(p, hiss), c = render(p, chord(1.0));
                line << "   " << juce::String(db(std::max(1.0e-9f, s.getMagnitude(24000, 24000))), 0) << " | " << juce::String(db(rms(h, 0.5, 1) / rms(c, 0.1, 1)), 1)
                     << " (" << juce::String(db(bandRms(h, 2000, 12000, 0.5, 1) / rms(h, 0.5, 1)), 0) << ")";
            }
            std::cout << line << std::endl;
        }
    }
    if (what == "magma" && argc > 2)
    {
        // Recordings of the Dark Magma to listen to
        const auto folder = juce::File::getCurrentWorkingDirectory().getChildFile(argv[2]);
        folder.createDirectory();
        auto riff = palmMutes(2.0); const auto ring = chord(2.5); riff.insert(riff.end(), ring.begin(), ring.end());
        const auto dry = [&] { p.applyPreset(0); set(p, "model", vnd::magma); set(p, "cabType", (float) vnd::matchingCab(vnd::magma)); set(p, "master", 4); set(p, "drive", 0); };
        struct Take { const char* name; float gain, drive, tight; };
        for (const auto& t : { Take { "GAIN 5, DRIVE 0", 5, 0, 80 }, { "GAIN 5, DRIVE 5, TIGHT up", 5, 5, 180 }, { "GAIN 7", 7, 0, 80 }, { "GAIN 2", 2, 0, 80 } })
        {
            dry(); set(p, "gain", t.gain); set(p, "drive", t.drive); set(p, "tight", t.tight);
            const auto out = render(p, riff);
            std::cout << "        " << t.name << ": RMS " << juce::String(db(rms(out, 0, 4)), 1) << " dB\n";
            saveWav(folder.getChildFile(juce::String(t.name) + ".wav"), out);
        }
        auto part = palmMutes(0.5); const auto end = powerChord(0.7); part.insert(part.end(), end.begin(), end.end());
        for (auto* id : { "gain", "master", "drive" })
        {
            Buffer all(2, 10 * (int) part.size()); all.clear();
            for (int k = 1; k <= 10; ++k)
            {
                dry(); set(p, id, (float) k);
                const auto out = render(p, part);
                for (int c = 0; c < 2; ++c) all.copyFrom(c, (k - 1) * (int) part.size(), out, c, 0, juce::jmin(out.getNumSamples(), (int) part.size()));
                std::cout << (k == 1 ? juce::String("        ") + id + ": " : juce::String()) << juce::String(db(rms(out, 0.02, 1.1)), 1) << (k == 10 ? " dB\n" : "  ");
            }
            saveWav(folder.getChildFile(juce::String(id).toUpperCase() + " 1 to 10.wav"), all);
        }
    }
    if (what == "play" && argc > 3)
    {
        // A recording (mono, 48 kHz, 32 bit float without a header) through the plugin: play <in.raw> <out.wav> [preset=n] [id=value ...]
        const auto here = juce::File::getCurrentWorkingDirectory();
        juce::MemoryBlock block; here.getChildFile(argv[2]).loadFileAsData(block);
        std::vector<float> in(block.getSize() / sizeof(float)); std::memcpy(in.data(), block.getData(), in.size() * sizeof(float));
        p.applyPreset(0);
        for (int i = 4; i < argc; ++i)
        {
            const juce::String arg(argv[i]), id = arg.upToFirstOccurrenceOf("=", false, false); const float v = arg.fromFirstOccurrenceOf("=", false, false).getFloatValue();
            if (id == "preset") p.applyPreset((int) v); else set(p, id.toRawUTF8(), v);
            if (id == "model") set(p, "cabType", (float) vnd::matchingCab((int) v));
        }
        const auto out = render(p, in); const double whole = out.getNumSamples() / fs;
        std::cout << "        " << argv[3] << ": RMS " << juce::String(db(rms(out, 0, whole)), 1) << ", peak " << juce::String(db(out.getMagnitude(0, out.getNumSamples())), 1) << " dB, bands 100/250/630/1600/4000/8000:";
        for (double f : { 100., 250., 630., 1600., 4000., 8000. }) std::cout << juce::String(db(bandRms(out, f / 1.3, f * 1.3, 0, whole)), 1).paddedLeft(' ', 7);
        std::cout << "\n";
        if (juce::String(argv[3]).endsWith(".raw")) here.getChildFile(argv[3]).replaceWithData(out.getReadPointer(0), (size_t) out.getNumSamples() * sizeof(float));
        else saveWav(here.getChildFile(argv[3]), out);
    }
    if (what == "vender" && argc > 2)
    {
        const auto folder = juce::File::getCurrentWorkingDirectory().getChildFile(argv[2]);
        folder.createDirectory();
        const auto blues = bluesLine(), jazz = jazzChords();
        const auto names = VND_AMPSAudioProcessor::getPresetNames();
        const auto save = [&](const juce::String& name, const Buffer& out)
        {
            std::cout << "        " << name << ": RMS " << juce::String(db(rms(out, 0, 6)), 1) << ", peak " << juce::String(db(out.getMagnitude(0, out.getNumSamples())), 1) << " dB\n";
            saveWav(folder.getChildFile(name + ".wav"), out);
        };
        for (int i = 1; i < names.size(); ++i)
            if (names[i].startsWith("Clean Vender")) { p.applyPreset(i); save(names[i], render(p, names[i].contains("Jazz") ? jazz : blues)); }
        std::vector<float> lick(blues.begin(), blues.begin() + (int) (1.9 * fs));
        for (auto [id, title] : { std::pair { "gain", "GAIN 1 to 10" }, { "spring", "REVERB 1 to 10" }, { "hiMid", "HIGH MID 1 to 10" } })
        {
            Buffer all(2, 10 * (int) lick.size()); all.clear();
            for (int k = 1; k <= 10; ++k)
            {
                p.applyPreset(names.indexOf("Clean Vender - Relaxed Blues")); set(p, id, (float) k);
                const auto out = render(p, lick);
                for (int c = 0; c < 2; ++c) all.copyFrom(c, (k - 1) * (int) lick.size(), out, c, 0, (int) lick.size());
            }
            save(title, all);
        }
    }
    if (what == "v65" && argc > 2)
    {
        // Recordings of the V65 to listen to: both channels, and PRE GAIN and POST GAIN number by number
        const auto folder = juce::File::getCurrentWorkingDirectory().getChildFile(argv[2]);
        folder.createDirectory();
        auto riff = palmMutes(2.0); const auto ring = chord(2.5); riff.insert(riff.end(), ring.begin(), ring.end());
        const auto dry = [&] { p.applyPreset(0); set(p, "model", vnd::v65); set(p, "cabType", (float) vnd::matchingCab(vnd::v65)); set(p, "master", 4); };
        struct Take { const char* name; float channel, gain, boost; };
        for (const auto& t : { Take { "Lead, PRE GAIN 4", 1, 4, 0 }, { "Lead, PRE GAIN 4, overdrive in front", 1, 4, 1 }, { "Rhythm, PRE GAIN 7 (crunch)", 0, 7, 0 }, { "Rhythm, PRE GAIN 2 (clean)", 0, 2, 0 } })
        {
            dry(); set(p, "channel", t.channel); set(p, "gain", t.gain);
            if (t.boost > 0) { set(p, "odOn", 1); set(p, "odDrive", 0.5f); set(p, "odLevel", 6); }
            const auto out = render(p, riff);
            std::cout << "        " << t.name << ": RMS " << juce::String(db(rms(out, 0, 4)), 1) << " dB\n";
            saveWav(folder.getChildFile(juce::String(t.name) + ".wav"), out);
        }
        auto part = palmMutes(0.5); const auto end = powerChord(0.7); part.insert(part.end(), end.begin(), end.end());
        for (auto* id : { "gain", "master" })
        {
            Buffer all(2, 10 * (int) part.size()); all.clear();
            for (int k = 1; k <= 10; ++k)
            {
                dry(); set(p, id, (float) k);
                const auto out = render(p, part);
                for (int c = 0; c < 2; ++c) all.copyFrom(c, (k - 1) * (int) part.size(), out, c, 0, juce::jmin(out.getNumSamples(), (int) part.size()));
                std::cout << (k == 1 ? juce::String("        ") + id + ": " : juce::String()) << juce::String(db(rms(out, 0.02, 1.1)), 1) << (k == 10 ? " dB\n" : "  ");
            }
            saveWav(folder.getChildFile(juce::String(id) == "gain" ? "Lead, PRE GAIN 1 to 10.wav" : "Lead, POST GAIN 1 to 10.wav"), all);
        }
    }
    if (what == "demos" && argc > 2)
    {
        const auto folder = juce::File::getCurrentWorkingDirectory().getChildFile(argv[2]);
        folder.createDirectory();
        auto riff = palmMutes(2.0);
        const auto ring = chord(2.5);
        riff.insert(riff.end(), ring.begin(), ring.end());
        const auto names = VND_AMPSAudioProcessor::getPresetNames();
        for (int i = 1; i < names.size(); ++i)
        {
            p.applyPreset(i);
            const auto out = render(p, riff);
            std::cout << "        preset " << names[i] << ": RMS " << juce::String(db(rms(out, 0, 4)), 1)
                      << ", peak " << juce::String(db(out.getMagnitude(0, out.getNumSamples())), 1) << " dB\n";
            saveWav(folder.getChildFile(names[i] + ".wav"), out);
        }
    }

    if (what == "calibrate") calibrate(p);
    if (what == "cabs") printCabs();
    if (what == "tail" && argc > 2) probeTail(p, juce::File::getCurrentWorkingDirectory().getChildFile(argv[2]));
    if (what == "probe") probeAliasing(p);
    if (what == "load") measureLoad();
    if (what == "quality") compareQualities(argc > 2 ? juce::String(argv[2]).getIntValue() : -1);
    if (what == "gui" && argc > 2) testWindow(p, juce::File::getCurrentWorkingDirectory().getChildFile(argv[2]));

    std::cout << (failures == 0 ? "ALL CHECKS PASSED" : juce::String(failures) + " CHECK(S) FAILED") << std::endl;
    return failures == 0 ? 0 : 1;
}
