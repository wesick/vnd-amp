#pragma once

#include "Filters.h"
#include <complex>
#include <vector>

namespace vnd
{
/** The V cabinets. A guitar speaker is described by its response curve, the cabinet by
    its size, its damping and whether the back is open. The curves follow the published
    character of each speaker type; they are models, not recordings of real cabinets. */
namespace speakers
{
    constexpr int numPoints = 15;
    constexpr double points[numPoints] { 60, 100, 200, 400, 700, 1000, 1500, 2000, 2500, 3000, 4000, 5000, 6000, 8000, 12000 };

    enum Type { T75, green25, vintage30, blueAlnico, jensen, sheffield, K100, heritage30 };

    /** dB, heard from a microphone close to the cone */
    constexpr double curves[][numPoints]
    {
        {  0.0,  1.5,  0.5, -2.5, -3.0, -1.5,  0.5,  2.0,  3.5,  4.5,  5.0,  2.5,  -4.0, -15, -30 },   // T75: scooped, crisp top
        { -1.0,  0.5,  1.0, -0.5,  1.0,  2.0,  3.5,  4.0,  3.5,  2.0,  0.0, -4.0, -10.0, -21, -36 },   // 25 W green: woody, soft top
        {  0.0,  1.0,  0.5, -1.5, -0.5,  1.0,  3.0,  4.5,  5.0,  4.5,  3.5,  0.0,  -7.0, -18, -33 },   // Vintage 30: strong upper mids
        { -1.0,  0.0,  0.5, -1.0,  0.0,  1.0,  2.0,  3.5,  5.0,  5.5,  4.5,  2.0,  -3.0, -13, -28 },   // Blue alnico: chime
        { -1.0,  0.0,  1.0, -1.5, -1.0,  0.0,  1.0,  2.5,  4.0,  5.0,  5.0,  3.0,  -1.0, -10, -24 },   // American ceramic: glass
        {  0.0,  1.5,  1.0, -1.0, -1.5, -0.5,  1.5,  3.0,  4.0,  4.0,  2.5, -2.0,  -8.5, -19, -34 },   // Sheffield: thick, dark top
        {  1.0,  2.5,  1.0, -1.5, -1.0,  0.5,  2.0,  3.5,  4.5,  4.5,  3.0, -1.0,  -8.0, -19, -34 },   // K100: deep and firm
        {  0.5,  1.5,  1.0, -0.5,  0.5,  1.5,  2.5,  3.5,  4.0,  4.0,  2.5, -1.5,  -7.5, -18, -33 },   // Heritage 30 W: big and rounded
    };

    struct Brand
    {
        Type speaker, second;        // two different speakers are mixed by the ear, so by the curve too
        double lowF, lowQ;           // resonance of the 4x12
        double depth;                // metres, inside
        bool open;
        double low, body, edge;      // dB at 130 Hz, 450 Hz, 3.2 kHz: wood, wadding, baffle
    };

    /** Same order as the names in PluginProcessor.cpp */
    constexpr Brand brands[]
    {
        { T75,        T75,        76, 1.05, 0.30, false,  0.0,  0.0,  0.0 },   // Poor Kid
        { green25,    green25,    82, 0.95, 0.28, false,  0.5,  0.5,  0.0 },   // Poor Kid Vintage
        { vintage30,  vintage30,  64, 1.20, 0.37, false,  2.0, -1.5, -1.0 },   // Dark Magma
        { vintage30,  vintage30,  70, 1.10, 0.34, false,  1.0, -2.0,  0.5 },   // Cold Steel
        { vintage30,  vintage30,  78, 1.15, 0.33, false,  0.5,  1.0, -0.5 },   // No Smoking
        { vintage30,  T75,        74, 1.00, 0.32, false,  0.5, -0.5,  0.5 },   // Black Waters
        { sheffield,  sheffield,  72, 1.10, 0.33, false,  1.0,  0.0,  0.0 },   // V65
        { vintage30,  green25,    68, 1.15, 0.36, false,  1.5,  0.0, -0.5 },   // Night Shift
        { K100,       vintage30,  66, 1.10, 0.36, false,  1.5, -1.5,  0.5 },   // Iron Lung
        { jensen,     jensen,     84, 0.75, 0.24, true,   0.0,  0.0,  0.5 },   // Clean
        { blueAlnico, blueAlnico, 86, 0.80, 0.24, true,   0.0,  0.5,  0.5 },   // Valnico
        { green25,    vintage30,  74, 1.05, 0.33, false,  1.0,  0.5,  0.0 },   // Loud Neighbor
    };
    constexpr int numBrands = (int) (sizeof(brands) / sizeof(brands[0]));

    inline double curve(Type t, double f)
    {
        const double* y = curves[(int) t];
        if (f <= points[0]) return y[0];
        if (f >= points[numPoints - 1]) return y[numPoints - 1] - 24.0 * std::log2(f / points[numPoints - 1]);
        int i = 0;
        while (f > points[i + 1]) ++i;
        const double x = std::log(f / points[i]) / std::log(points[i + 1] / points[i]);
        const double a = y[std::max(0, i - 1)], b = y[i], c = y[i + 1], d = y[std::min(numPoints - 1, i + 2)];
        return b + 0.5 * x * (c - a + x * (2 * a - 5 * b + 4 * c - d + x * (3 * (b - c) + d - a)));
    }

    inline void fft(std::vector<std::complex<double>>& v, bool inverse)
    {
        const size_t n = v.size();
        for (size_t i = 1, j = 0; i < n; ++i)
        {
            size_t bit = n >> 1;
            for (; j & bit; bit >>= 1) j ^= bit;
            j ^= bit;
            if (i < j) std::swap(v[i], v[j]);
        }
        std::vector<std::complex<double>> turn(n / 2);
        for (size_t i = 0; i < n / 2; ++i) turn[i] = std::polar(1.0, (inverse ? 2 : -2) * pi * (double) i / (double) n);
        for (size_t len = 2; len <= n; len <<= 1)
            for (size_t i = 0; i < n; i += len)
                for (size_t k = 0; k < len / 2; ++k)
                {
                    const auto a = v[i + k], b = v[i + k + len / 2] * turn[k * (n / len)];
                    v[i + k] = a + b; v[i + k + len / 2] = a - b;
                }
    }

    /** The impulse response of the speakers in their box, without microphone.
        A cone reacts as early as it can, so this is the minimum phase version of the curve. */
    inline std::vector<double> impulse(int brand, bool four, double position, double fs, size_t length)
    {
        const auto& b = brands[brand];
        struct Mode { double f, q, db; };
        std::vector<Mode> modes;

        // Cone break-up: dozens of narrow resonances, and moving the microphone changes how they add up
        unsigned seed = 401u + 97u * (unsigned) brand + (four ? 13u : 0u);
        const auto random = [&seed] { seed = seed * 1664525u + 1013904223u; return (seed >> 16) / 65535.0; };
        const int count = 30;
        for (int k = 0; k < count; ++k)
        {
            const double f = 600.0 * std::pow(7500.0 / 600.0, (k + random()) / count), q = 7 + 11 * random(), a = 0.8 + 1.7 * random();
            modes.push_back({ f, q, a * std::sin(2 * pi * random() + 2.2 * position) });
        }
        // Standing waves inside the box
        if (! b.open)
        {
            const double side = four ? 0.68 : 0.62;
            modes.push_back({ 172.0 / b.depth, 5, four ? 1.2 : 1.6 });
            modes.push_back({ 172.0 / side, 4, -1.3 });
            modes.push_back({ 344.0 / side, 6, 0.9 });
        }

        size_t n = 16384;
        while ((double) n < 0.25 * fs) n *= 2;
        std::vector<std::complex<double>> v(n);
        for (size_t i = 0; i <= n / 2; ++i)
        {
            const double f = std::max(10.0, (double) i * fs / (double) n);
            double db = 10 * std::log10(0.5 * (std::pow(10.0, 0.1 * curve(b.speaker, f)) + std::pow(10.0, 0.1 * curve(b.second, f))));
            for (const auto& m : modes)
            {
                const double x = m.q * (f / m.f - m.f / f);
                db += m.db / (1.0 + x * x);
            }
            v[i] = v[(n - i) % n] = std::max(-90.0, db) * std::log(10.0) / 20.0;
        }
        fft(v, true);                                       // cepstrum
        for (size_t i = 0; i < n; ++i)
            v[i] *= (i == 0 || i == n / 2 ? 1.0 : i < n / 2 ? 2.0 : 0.0) / (double) n;
        fft(v, false);
        for (auto& x : v) x = std::exp(x);
        fft(v, true);
        std::vector<double> ir(length);
        for (size_t i = 0; i < std::min(length, n / 2); ++i) ir[i] = v[i].real() / (double) n;

        // The box: how low it goes, how firmly, and what four speakers add over two
        std::vector<Biquad> chain(5);
        chain[0].highPass(fs, b.lowF * (four ? 1.0 : 1.16), b.lowQ * (four ? 1.0 : 0.88));
        chain[1].peak(fs, four ? 125 : 145, 0.9, b.low + (b.open ? 0.5 : 2.5) + (four ? 1.0 : -0.5));
        chain[2].peak(fs, 450, 0.7, b.body - (four ? 0.6 : 0.2));
        chain[3].peak(fs, 3200, 0.7, b.edge);
        chain[4].lowShelf(fs, 110, b.open ? -2.5 : 0.0);
        for (auto& c : chain) for (double& x : ir) x = c.process(x);
        return ir;
    }
}
}
