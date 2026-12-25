#pragma once

#include "Speakers.h"
#include <vector>

namespace vnd
{
struct CabSettings
{
    int cab = 0, mic = 0;
    double position = 30, distance = 10;
    bool operator==(const CabSettings& o) const
    {
        return cab == o.cab && mic == o.mic && std::abs(position - o.position) < 0.05 && std::abs(distance - o.distance) < 0.05;
    }
};

/** Scales an impulse response so that its average gain from 80 Hz to 5 kHz
    (per octave) is 0 dB: every cab and every loaded IR lands at a similar volume. */
inline void normaliseIR(std::vector<float>& ir, double fs)
{
    double power = 0;
    const int points = 48;
    for (int k = 0; k < points; ++k)
    {
        const double w = 2 * pi * 80.0 * std::pow(5000.0 / 80.0, k / (points - 1.0)) / fs, c = 2 * std::cos(w);
        double s1 = 0, s2 = 0;
        for (float v : ir) { const double s0 = v + c * s1 - s2; s2 = s1; s1 = s0; }
        power += s1 * s1 + s2 * s2 - c * s1 * s2;
    }
    const double g = 1.0 / std::sqrt(std::max(power / points, 1.0e-12));
    for (float& v : ir) v = (float) (v * g);
}

constexpr int numMics = 7;            // 57, 421, 121, 87, 609, 47, 251
constexpr int numStyleCabs = 7;       // cabinets 0..6 are the VND style, then every V brand as 2x12 and 4x12
constexpr int numCabs = numStyleCabs + 2 * speakers::numBrands;
constexpr int oneFifteen = 100, eightTen = 101, fourTen = 102;       // the bass cabinets, outside the guitar's list

/** Builds a speaker cabinet + microphone impulse response from filters.
    These are modelled approximations, not recordings of real cabinets. */
inline std::vector<float> makeCabinetIR(const CabSettings& s, double fs, bool blends = true)
{
    struct Eq { double f, q, db; };
    struct Cab { double lowF, lowQ; Eq eq[5]; double highF, highQ, reflectMs, reflectGain; };

    static const Cab cabs[]
    {
        // British 4x12, V30 type speakers
        { 78, 0.95, { { 118, 1.0, 3.0 }, { 400, 0.8, -4.0 }, { 1500, 0.9, 1.5 }, { 2700, 0.9, 1.5 }, { 5300, 3.0, -2.5 } }, 6300, 0.80, 0.83, 0.12 },
        // British 4x12, 25 W greenback type speakers
        { 84, 0.90, { { 135, 0.9, 2.5 }, { 380, 0.9, -2.0 }, { 1300, 0.8, 2.0 }, { 2400, 1.0, 2.0 }, { 4600, 2.5, -2.5 } }, 5600, 0.75, 0.83, 0.12 },
        // German 4x12, V30 type speakers, deeper and tighter
        { 70, 1.05, { { 105, 1.1, 3.8 }, { 450, 0.7, -5.0 }, { 1700, 1.0, 1.5 }, { 3000, 0.9, 1.7 }, { 5700, 3.0, -2.5 } }, 6600, 0.80, 0.97, 0.10 },
        // American open back 2x12
        { 92, 0.75, { { 180, 1.0, 1.5 }, { 550, 0.9, -2.0 }, { 1600, 1.0, 0.5 }, { 3000, 1.0, 3.0 }, { 4800, 2.0, 1.5 } }, 6800, 0.75, 1.90, 0.20 },
        // Bass 8x10 sealed
        { 50, 0.80, { { 95, 0.9, 2.5 }, { 320, 1.0, -2.0 }, { 850, 1.0, 1.5 }, { 2100, 1.2, 2.5 }, { 3300, 2.5, -1.5 } }, 5000, 0.72, 0.70, 0.10 },
        // Bass 4x10 with tweeter
        { 42, 0.90, { { 70, 1.0, 2.5 }, { 400, 0.8, -3.0 }, { 1200, 1.0, 0.5 }, { 2800, 1.2, 2.0 }, { 5500, 1.0, 2.0 } }, 9500, 0.70, 0.75, 0.08 },
        // American oversized 4x12, V30 type speakers
        { 66, 1.10, { { 98, 1.0, 4.2 }, { 420, 0.7, -4.5 }, { 1400, 0.9, 1.0 }, { 2600, 0.8, 1.2 }, { 5100, 2.5, -2.5 } }, 6100, 0.80, 1.05, 0.12 },
    };
    // Low shelf 160 Hz, presence peak, top shelf 6.5 kHz
    struct Mic { double lowDb; Eq peak; double topDb; };
    static const Mic mics[]
    {
        { -1.5, { 4800, 0.8, 2.5 }, 0.0 },    // Dynamic 57
        {  1.5, { 3800, 0.6, 1.5 }, 1.0 },    // Dynamic 421
        {  2.5, { 1800, 0.6, -0.5 }, -4.5 },  // Ribbon 121
        {  0.5, { 9000, 0.8, 1.5 }, 1.5 },    // Condenser 87
        { 1.0,  { 3000, 0.7, 2.0 }, -2.0 },   // Flat 609
        { 2.5,  { 3500, 0.6, 1.0 }, 0.5 },    // Tube 47
        { 1.0,  { 11000, 0.7, 2.5 }, 2.0 },   // Tube 251
    };

    // Two microphones on the same speaker, in phase (the bass side's "57 + 421" and "57 + 121")
    if (blends && (s.mic == 4 || s.mic == 5))
    {
        auto a = s, b = s;
        a.mic = 0;
        b.mic = s.mic == 4 ? 1 : 2;
        auto ir = makeCabinetIR(a, fs);
        const auto second = makeCabinetIR(b, fs);
        for (size_t i = 0; i < ir.size(); ++i) ir[i] = 0.5f * (ir[i] + second[i]);
        normaliseIR(ir, fs);
        return ir;
    }

    // The bass cabinets: one 15, eight 10s, four 10s with a horn
    static const Cab bassCabs[]
    {
        { 34, 1.10, { { 60, 1.0, 4.0 }, { 250, 1.0, -1.0 }, { 700, 1.0, 1.0 }, { 1600, 1.2, 0.5 }, { 3000, 2.0, -4.0 } }, 2900, 0.70, 0.90, 0.12 },
        { 40, 0.90, { { 80, 0.8, 4.0 }, { 300, 1.0, -2.0 }, { 800, 1.0, 1.0 }, { 2000, 1.2, 0.5 }, { 3300, 2.5, -3.0 } }, 3800, 0.72, 0.70, 0.10 },
        { 38, 0.90, { { 68, 0.9, 3.5 }, { 400, 0.8, -2.5 }, { 1200, 1.0, 0.5 }, { 2800, 1.2, 1.0 }, { 5500, 1.0, 0.0 } }, 6000, 0.70, 0.75, 0.08 },
    };
    const bool bassCab = s.cab >= oneFifteen;
    const double micVoice = bassCab ? 0.35 : 1.0;        // the guitar's presence bumps, mostly taken back
    const int number = bassCab ? 4 : std::clamp(s.cab, 0, numCabs - 1);
    const bool series = number >= numStyleCabs;
    const auto& cab = bassCab ? bassCabs[std::min(s.cab - oneFifteen, 2)] : cabs[series ? 0 : number];
    const auto& mic = mics[std::clamp(s.mic, 0, numMics - 1)];
    const double pos = s.position / 100.0, dist = s.distance / 100.0;

    std::vector<Biquad> chain;
    const auto add = [&chain](auto&& setup) { chain.emplace_back(); setup(chain.back()); };

    if (! series)
    {
        add([&](Biquad& b) { b.highPass(fs, cab.lowF, cab.lowQ); });
        for (const auto& e : cab.eq) add([&](Biquad& b) { b.peak(fs, e.f, e.q, e.db); });
        add([&](Biquad& b) { b.lowPass(fs, cab.highF, cab.highQ); });
        add([&](Biquad& b) { b.lowPass(fs, cab.highF * 1.15, 0.60); });
        add([&](Biquad& b) { b.lowPass(fs, cab.highF * 1.60, 0.60); });

        // Cone break-up: a real speaker is never smooth, it has many small narrow bumps and dips
        unsigned seed = 17u + 31u * (unsigned) number;
        for (int k = 0; k < 16; ++k)
        {
            seed = seed * 1664525u + 1013904223u;
            const double r1 = (seed >> 16) / 65535.0;
            seed = seed * 1664525u + 1013904223u;
            const double r2 = (seed >> 16) / 65535.0;
            const double f = 550.0 * std::pow(6500.0 / 550.0, (k + r1) / 16.0);
            add([&](Biquad& b) { b.peak(fs, f, 5.0 + 5.0 * r2, ((k & 1) ? -1 : 1) * (0.8 + 1.8 * r2) * (bassCab ? 0.35 : 1.0)); });
        }
    }

    add([&](Biquad& b) { b.lowShelf(fs, 160, (bassCab ? 2.0 : mic.lowDb) + 2.0 - 6.0 * dist); });       // proximity effect
    add([&](Biquad& b) { b.peak(fs, mic.peak.f, mic.peak.q, mic.peak.db * micVoice); });
    add([&](Biquad& b) { b.highShelf(fs, 6500, mic.topDb * micVoice); });
    add([&](Biquad& b) { b.highShelf(fs, 2600, 1.0 - 7.0 * pos); });                  // cap to cone edge
    add([&](Biquad& b) { b.peak(fs, 350, 0.7, 1.5 * pos); });

    std::vector<float> ir((size_t) (fs * 0.060), 0.0f);
    const auto put = [&](double ms, double g)
    {
        const double at = ms * 0.001 * fs;
        const auto i = (size_t) at;
        const double frac = at - (double) i;
        if (i + 1 < ir.size()) { ir[i] += (float) (g * (1 - frac)); ir[i + 1] += (float) (g * frac); }
    };
    ir[0] = 1.0f;
    if (! series)
    {
        put(cab.reflectMs, -cab.reflectGain);             // back panel
        put(cab.reflectMs * 2.37, cab.reflectGain * 0.55);
    }
    else if (speakers::brands[(number - numStyleCabs) / 2].open)
        put(3.1, -0.16);                                  // the back of the cone, off the wall behind
    put(2.6 + 1.5 * dist, 0.05 + 0.22 * dist);            // floor
    put(7.9, 0.10 * dist);
    put(12.7, -0.08 * dist);

    if (series)
    {
        const auto speaker = speakers::impulse((number - numStyleCabs) / 2, (number - numStyleCabs) % 2 == 1, pos, fs, ir.size());
        std::vector<float> both(ir.size(), 0.0f);
        for (size_t i = 0; i < ir.size(); ++i)
            if (std::abs(ir[i]) > 0)
                for (size_t k = 0; i + k < ir.size(); ++k) both[i + k] += (float) (ir[i] * speaker[k]);
        ir = std::move(both);
    }

    for (auto& f : chain)
        for (float& v : ir) v = (float) f.process(v);

    const size_t fade = ir.size() / 4;
    for (size_t i = 0; i < fade; ++i)
        ir[ir.size() - 1 - i] *= (float) (0.5 - 0.5 * std::cos(pi * (double) i / (double) fade));

    normaliseIR(ir, fs);
    return ir;
}

/** One of the two microphones in front of a guitar cabinet. */
struct MicSettings
{
    int mic = 0;                    // -1: not there
    double position = 30, distance = 10, levelDb = 0, pan = 0;     // pan -100..100
    bool flip = false, toRoom = false;
    double roomDb = -6;
    bool operator==(const MicSettings& o) const
    {
        const auto same = [](double a, double b) { return std::abs(a - b) < 0.05; };
        return mic == o.mic && flip == o.flip && toRoom == o.toRoom && same(position, o.position) && same(distance, o.distance)
               && same(levelDb, o.levelDb) && same(pan, o.pan) && same(roomDb, o.roomDb);
    }
};

/** What the two microphones hear, for the left and right side, and what of it goes to the room.
    At 0 dB, in the middle and in phase it is exactly as loud as one microphone. */
struct MicMix { std::vector<float> left, right, room; };

inline MicMix mixMics(int cab, const MicSettings& one, const MicSettings& two, double fs)
{
    const MicSettings* mics[] { &one, &two };
    std::vector<float> heard[2];
    for (int m = 0; m < 2; ++m)
        if (mics[m]->mic >= 0)
            heard[m] = makeCabinetIR({ cab, mics[m]->mic, mics[m]->position, mics[m]->distance }, fs, false);

    const size_t length = std::max(heard[0].size(), heard[1].size());
    MicMix out;
    out.left.assign(std::max<size_t>(length, 1), 0.0f);
    out.right = out.room = out.left;
    if (length == 0) return out;

    // The loudness of the pair as they stand at 0 dB sets the scale, so that the level knobs are heard as levels
    const float share = ! heard[0].empty() && ! heard[1].empty() ? 0.5f : 1.0f;
    std::vector<float> unity(length, 0.0f);
    for (const auto& h : heard)
        for (size_t i = 0; i < h.size(); ++i) unity[i] += share * h[i];
    auto scaled = unity;
    normaliseIR(scaled, fs);
    size_t loudest = 0;
    for (size_t i = 1; i < length; ++i) if (std::abs(unity[i]) > std::abs(unity[loudest])) loudest = i;
    const float scale = std::abs(unity[loudest]) > 0 ? scaled[loudest] / unity[loudest] : 1.0f;

    for (int m = 0; m < 2; ++m)
    {
        const auto& s = *mics[m];
        const float g = scale * share * (float) (dbToGain(s.levelDb) * (s.flip ? -1.0 : 1.0));
        const float l = g * (float) std::min(1.0, 1.0 - s.pan / 100.0), r = g * (float) std::min(1.0, 1.0 + s.pan / 100.0);
        const float toRoom = s.toRoom ? g * (float) dbToGain(s.roomDb) : 0.0f;
        for (size_t i = 0; i < heard[m].size(); ++i)
        {
            out.left[i] += l * heard[m][i];
            out.right[i] += r * heard[m][i];
            out.room[i] += toRoom * heard[m][i];
        }
    }
    return out;
}
}
