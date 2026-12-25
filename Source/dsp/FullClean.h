#pragma once

#include "FullCircuit.h"
#include <array>

/** The American clean combo of 1963, two 12 inch and springs, from the factory drawing "AB763": the channel with
    the reverb, from the jack to the speakers, its feedback included. MASTER sits where the same factory put it
    ten years later (drawing 010182). LOW MID is the MIDDLE of the drawing. The original has no HIGH MID: at 5 it
    does nothing at all.
    Tests/FullCircuitReference.cpp solves the same drawing exactly and compares. */
namespace vnd::full
{
/** Two long springs side by side. Low notes run through a spring fast and those near its limit crawl, so every
    echo comes back bent into a chirp: chains of all-pass filters bend it, a loop brings it back again and again.
    The way of building it follows Valimaki, Parker and Abel (JAES 2010). Runs near 48 kHz whatever the rate outside,
    a spring carries nothing above 4.5 kHz. */
class Springs
{
public:
    static constexpr double limitHz = 4300;

    void reset()
    {
        for (auto& s : springs) { s.first.fill(0); s.second.fill(0); s.back = 0; s.damp = 0; for (auto& h : s.half) h.fill(0); }
        for (auto* b : { &in1, &in2, &lows }) b->reset();
        for (auto& b : top) b.reset();
        coil = 0; count = 0; write = 0; phase = 0; last = next = 0; wander = 0; seed = 1;
    }

    void set(double fs)
    {
        if (std::abs(fs - rate) < 0.5) return;
        rate = fs;
        // The whole step in which the chains are laid out has to meet the limit of the springs
        double best = 1e9;
        for (int k = 5; k <= 7; ++k)
        {
            const int s = std::max(1, (int) std::lround(fs / (2 * k * limitHz)));
            const double miss = std::abs(fs / s / (2 * k) / limitHz - 1) + (fs / s < 40000 ? 1 : 0);
            if (miss < best) { best = miss; every = s; stretch = k; }
        }
        slow = fs / every;
        in1.lowPass(fs, 9000, 0.541); in2.lowPass(fs, 9000, 1.307);
        lows.highPass(slow, 90, 0.6);
        const double q[3] { 0.518, 0.707, 1.932 };
        for (int i = 0; i < 3; ++i) top[(size_t) i].lowPass(slow, 0.94 * limitHz, q[i]);
        coilPer = 1 - std::exp(-2 * pi * 326 / slow);           // 8 ohm coil of 1.27 mH behind the valves and the transformer
        const double seconds[2] { 0.033, 0.041 };               // end to end, the usual figure for this tank
        for (int i = 0; i < 2; ++i)
        {
            springs[(size_t) i].delay = std::min((double) length - 8, seconds[i] * slow - stages * stretch * (1 - bend[i]) / (1 + bend[i]));
            springs[(size_t) i].keep = std::pow(10.0, -3.0 * 2 * seconds[i] / 3.0);         // gone in 3 s, the long version
        }
        reset();
    }

    /** Volts on the grid of the driver in, volts out of the tank. */
    inline double process(double grid)
    {
        const double x = in2.process(in1.process(grid));
        if (++count >= every) { count = 0; last = next; next = tick(x); }
        return last + (next - last) * (count + 1) / every;
    }

private:
    static constexpr int stages = 50, length = 4096;
    static constexpr double bend[2] { 0.62, 0.57 };
    struct Spring
    {
        std::array<double, length> first {}, second {};
        std::array<double, stages * 8> half[2];
        double delay = 1000, keep = 0.8, back = 0, damp = 0;
    };

    /** Half the way, bent. */
    inline double run(Spring& s, int h, double x, double a)
    {
        double* z = s.half[h].data() + phase * stages;
        for (int i = 0; i < stages; ++i) { const double y = a * x + z[i]; z[i] = x - a * y; x = y; }
        return x;
    }

    inline double read(const std::array<double, length>& line, double back) const
    {
        const int whole = (int) back; const double part = back - whole;
        const double a = line[(size_t) ((write - whole) & (length - 1))], b = line[(size_t) ((write - whole - 1) & (length - 1))];
        return a + part * (b - a);
    }

    double tick(double grid)
    {
        // The two halves of the driver give what they have and no more; the coil takes less and less of the highs
        const double push = 9.0 * std::tanh(grid / 9.0) * 60.0 / 56.0 / 2.6;
        coil += coilPer * (push - coil);
        double x = 0.25 * std::tanh(coil / 0.25);
        x = lows.process(x);
        for (auto& b : top) x = b.process(x);

        seed = seed * 1664525u + 1013904223u;
        wander += 0.0004 * ((double) (seed >> 8) / 8388608.0 - 1.0 - wander);           // no two echoes quite alike
        double out = 0;
        write = (write + 1) & (length - 1); phase = phase + 1 >= stretch ? 0 : phase + 1;
        for (int i = 0; i < 2; ++i)
        {
            auto& s = springs[(size_t) i];
            s.first[(size_t) write] = x + s.back;
            const double there = run(s, 0, read(s.first, s.delay + 60 * wander), bend[i]);
            s.second[(size_t) write] = there;
            const double home = run(s, 1, read(s.second, s.delay), bend[i]);
            s.damp += 0.75 * (home - s.damp);
            s.back = s.keep * s.damp;
            out += i == 0 ? there : -there;
        }
        return out * perAmp;
    }

    /** Volts out for each ampere in: about 5 mV for 28 mA. */
    static constexpr double perAmp = 0.232 * 0.175;

    double rate = 0, slow = 48000, coilPer = 0.04, coil = 0, last = 0, next = 0, wander = 0;
    int every = 8, stretch = 5, count = 0, write = 0, phase = 0;
    unsigned seed = 1;
    Spring springs[2];
    Biquad in1, in2, lows; std::array<Biquad, 3> top;
};

struct CleanParts
{
    static constexpr double k = 1e3;
    const Valve v2a { 410, 100*k, 1500 };
    const Valve shared { 410, 100*k, 1640 };       // two valves on one 820 ohm: each sees it double
    const double neighbour = [this]
    {
        const double h = 1e-3, y = shared.plateVolts - shared.cathode, x = -shared.cathode, i = plateAmps(y, x);
        const double gm = (plateAmps(y, x + h) - i) / h, gp = (plateAmps(y + h, x) - i) / h;
        return (gm + gp) / (1 + gp * 100*k);
    }();
    const Inverter inverter { 450, 82*k, 100*k, 22.1*k, 60*k, plateAmpsAT7 };
    // 460 V, -52 V on the grids. Four valves into 2 k, 4 ohm
    const Pentode sixl6 { 8.7, 1.35, 1460, 48, 12, 460, 458, 0.029, 1000, 1 / 11.2 };
    const Pentode el34  { 11.0, 1.35, 650, 60, 24, 460, 458, 0.033, 1000, 1 / 11.2 };
};

inline const CleanParts& getCleanParts() { static const CleanParts p; return p; }

class Clean
{
public:
    static constexpr double sourceOhm = 44e3, gridLeak = 1.9e6;     // guitar and the two 68 k; the 1 M of the inverter follows the signal halfway

    static void warmUp() { getParts(); getCleanParts(); getPentode(EL84); }

    void reset()
    {
        input.reset(); tone.reset(); mix.reset(); bus.reset(); springs.reset(); upper.reset();
        for (auto* s : { &s1, &s2, &s3 }) s->reset();
        power.reset(); plainLow.reset(); colour.reset(); wet = 0;
    }

    void set(double fs, int valve, double gain, double bright, double bass, double lowMid, double highMid, double treble, double reverb, double master)
    {
        constexpr double k = 1e3, M = 1e6, u = 1e-6, n = 1e-9, p = 1e-12, wire = 9.6*p;
        const auto& v = getCleanParts();
        plain = valve == valveOff; coloured = plain || valve == EL34 || valve == EL84;
        s1.set(v.v2a, 25*u, fs); s2.set(v.shared, 25*u, fs, v.neighbour); s3.set(v.shared, 25*u, fs, v.neighbour);

        input.begin();
        input.r(1, 0, sourceOhm); input.r(1, 0, 1*M); input.c(1, 0, wire, fs);
        input.finish({ 1 }, { 1 });

        // Plate, tone controls, VOLUME with its bright capacitor, next grid
        const double t = audioPot(treble, 0.10), b = audioPot(bass, 0.10), m = audioPot(lowMid, 0.10), vol = audioPot(gain, 0.10);
        tone.begin();
        tone.r(1, 0, 100*k); tone.c(1, 2, 250*p, fs); tone.r(1, 3, 100*k); tone.c(3, 4, 100*n, fs); tone.c(3, 5, 47*n, fs);
        tone.r(2, 6, 250*k * (1 - t) + 50); tone.r(6, 4, 250*k * t + 50); tone.r(4, 5, 250*k * b + 50); tone.r(5, 0, 10*k * m + 20);
        tone.r(6, 7, 1*M * (1 - vol) + 50); tone.r(7, 0, 1*M * vol + 10); tone.c(6, 7, bright * 120*p, fs); tone.c(7, 0, wire, fs);
        tone.finish({ 1, 7 }, { 1, 7 });

        // The dry sound through 3.3 M, the springs through 470 k, and the driver of the springs behind 500 pF
        const double wetPart = std::clamp(reverb / 10, 0.0, 1.0);
        mix.begin();
        mix.r(1, 0, 100*k); mix.c(1, 2, 20*n, fs); mix.r(2, 3, 3.3*M); mix.c(2, 3, 10*p, fs); mix.r(3, 0, 220*k); mix.c(3, 0, wire, fs);
        mix.r(4, 0, 38*k); mix.c(4, 5, 3*n, fs); mix.r(5, 6, 100*k * (1 - wetPart) + 50); mix.r(6, 0, 100*k * wetPart + 1); mix.r(6, 3, 470*k);
        mix.c(2, 7, 500*p, fs); mix.r(7, 0, 1*M);
        mix.finish({ 1, 3, 4 }, { 1, 3, 7 });
        springs.set(fs);

        // The vibrato pot and the other channel hang on here as well
        const double loud = audioPot(master, 0.10);
        bus.begin();
        bus.r(1, 0, 100*k); bus.c(1, 2, 100*n, fs); bus.r(2, 0, 50*k); bus.r(2, 3, 220*k); bus.r(3, 0, 258*k);
        bus.r(3, 4, 1*M * (1 - loud) + 50); bus.r(4, 0, 1*M * loud + 10); bus.c(4, 5, 1*n, fs); bus.r(5, 0, gridLeak); bus.c(5, 0, 40*p, fs);
        bus.finish({ 1 }, { 1, 5 });

        flat = std::abs(highMid - 5) < 1e-6;
        upper.peak(fs, 1900, 0.65, (highMid - 5) * 1.6);

        power.setPlain(fs, valve == EL34 ? v.el34 : valve == EL84 ? getPentode(EL84) : v.sixl6, v.inverter, 820, 100);
        plainLow.setCutoff(fs, 15000);
        if (coloured) colour.set(fs, valve);
        makeUp(gain, master, valve);
    }

    inline double process(double x)
    {
        const auto& t = getParts().triode;
        const double in = x / sourceOhm;
        s1.settle(t, input.open(0) + input.ohms(0, 0) * in, tone.open(0), input.ohms(0, 0), tone.ohms(0, 0));
        input.step({ in - s1.gridOut });
        s2.settle(t, tone.open(1) - tone.ohms(1, 0) * s1.plateOut, mix.open(0) + mix.ohms(0, 2) * wet, tone.ohms(1, 1), mix.ohms(0, 0));
        tone.step({ -s1.plateOut, -s2.gridOut });
        s3.settle(t, mix.open(1) - mix.ohms(1, 0) * s2.plateOut + mix.ohms(1, 2) * wet, bus.open(0), mix.ohms(1, 1), bus.ohms(0, 0));
        const double sent = mix.open(2) - mix.ohms(2, 0) * s2.plateOut - mix.ohms(2, 1) * s3.gridOut + mix.ohms(2, 2) * wet;
        mix.step({ -s2.plateOut, -s3.gridOut, wet });
        inverterVolts = bus.open(1) - bus.ohms(1, 0) * s3.plateOut;
        bus.step({ -s3.plateOut });

        // The springs answer into the valve that recovers them: 1.6 mA for a volt, 1 mA at most
        wet = -1e-3 * std::tanh(1.6 * springs.process(sent));

        const double g = flat ? (upper.process(inverterVolts), inverterVolts) : upper.process(inverterVolts);
        const double y = (plain ? plainLow.low(g / std::pow(1 + std::pow(std::abs(g) / 5.0, 6.0), 1 / 6.0)) * plainLevel : power.process(g) * level) * out;
        return coloured ? colour.process(y) : y;
    }

    double inverterVolts = 0, wet = 0;

private:
    /** GAIN and MASTER turn up the whole amplifier. Part of it is kept as drive and bloom, not as a jump in level. */
    void makeUp(double gain, double master, int valve)
    {
        static const double byGain[11] { -22, -12.7, -8.2, -5.1, -2.4, 0, 2.9, 5.6, 8.0, 9.6, 10.8 };
        static const double byMaster[11] { -24, -13.9, -9.0, -5.5, -2.6, 0, 3.0, 5.9, 8.6, 11.2, 13.4 };
        const auto at = [](const double* t, double knob) { const double k = std::clamp(knob, 0.0, 9.999); return t[(int) k] + (k - std::floor(k)) * (t[(int) k + 1] - t[(int) k]); };
        const double other = valve == EL84 ? -1.8 : valve == EL34 ? -0.7 : valve == valveOff ? -3.0 : 0;
        out = dbToGain(9.0 + other - at(byGain, gain) - at(byMaster, master));
    }

    static constexpr double level = 1.0 / 45, plainLevel = 0.28;
    double out = 1;
    bool plain = false, coloured = false, flat = true;
    Net<1, 1, 1, 1> input; Net<7, 5, 2, 2> tone; Net<7, 5, 3, 3> mix; Net<5, 3, 1, 2> bus;
    Stage s1, s2, s3;
    Springs springs;
    Biquad upper;
    PowerStage power;
    OnePole plainLow;
    ValveVoice colour;
};
}
