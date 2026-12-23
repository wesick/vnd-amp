#pragma once

#include <algorithm>
#include <cmath>

namespace vnd
{
constexpr double pi = 3.14159265358979323846;

inline double dbToGain(double db) { return std::pow(10.0, db / 20.0); }
inline double gainToDb(double g) { return 20.0 * std::log10(std::max(g, 1.0e-9)); }

/** Second order filter (RBJ designs), double precision so that low corner
    frequencies stay accurate at the oversampled rate. */
struct Biquad
{
    double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;

    void reset() { z1 = z2 = 0; }

    inline double process(double x)
    {
        const double y = b0 * x + z1;
        z1 = b1 * x - a1 * y + z2;
        z2 = b2 * x - a2 * y;
        return y;
    }

    void set(double B0, double B1, double B2, double A0, double A1, double A2)
    {
        b0 = B0 / A0; b1 = B1 / A0; b2 = B2 / A0; a1 = A1 / A0; a2 = A2 / A0;
    }

    static double omega(double fs, double f) { return 2.0 * pi * std::clamp(f, 5.0, fs * 0.47) / fs; }

    void highPass(double fs, double f, double q)
    {
        const double w = omega(fs, f), c = std::cos(w), a = std::sin(w) / (2 * q);
        set((1 + c) / 2, -(1 + c), (1 + c) / 2, 1 + a, -2 * c, 1 - a);
    }

    void lowPass(double fs, double f, double q)
    {
        const double w = omega(fs, f), c = std::cos(w), a = std::sin(w) / (2 * q);
        set((1 - c) / 2, 1 - c, (1 - c) / 2, 1 + a, -2 * c, 1 - a);
    }

    /** Band pass with 0 dB at the centre. */
    void bandPass(double fs, double f, double q)
    {
        const double w = omega(fs, f), c = std::cos(w), a = std::sin(w) / (2 * q);
        set(a, 0, -a, 1 + a, -2 * c, 1 - a);
    }

    void peak(double fs, double f, double q, double db)
    {
        const double w = omega(fs, f), c = std::cos(w), a = std::sin(w) / (2 * q), A = std::pow(10.0, db / 40.0);
        set(1 + a * A, -2 * c, 1 - a * A, 1 + a / A, -2 * c, 1 - a / A);
    }

    void lowShelf(double fs, double f, double db)
    {
        const double w = omega(fs, f), c = std::cos(w), A = std::pow(10.0, db / 40.0);
        const double s = 2 * std::sqrt(A) * std::sin(w) / (2 * 0.7071);
        set(A * ((A + 1) - (A - 1) * c + s), 2 * A * ((A - 1) - (A + 1) * c), A * ((A + 1) - (A - 1) * c - s),
            (A + 1) + (A - 1) * c + s, -2 * ((A - 1) + (A + 1) * c), (A + 1) + (A - 1) * c - s);
    }

    void highShelf(double fs, double f, double db)
    {
        const double w = omega(fs, f), c = std::cos(w), A = std::pow(10.0, db / 40.0);
        const double s = 2 * std::sqrt(A) * std::sin(w) / (2 * 0.7071);
        set(A * ((A + 1) + (A - 1) * c + s), -2 * A * ((A - 1) + (A + 1) * c), A * ((A + 1) + (A - 1) * c - s),
            (A + 1) - (A - 1) * c + s, 2 * ((A - 1) - (A + 1) * c), (A + 1) - (A - 1) * c - s);
    }
};

struct OnePole
{
    double a = 0, z = 0;
    void setCutoff(double fs, double f) { a = 1.0 - std::exp(-2.0 * pi * std::min(f, fs * 0.45) / fs); }
    void reset() { z = 0; }
    inline double low(double x)  { z += a * (x - z); return z; }
    inline double high(double x) { return x - low(x); }
};

/** The passive treble/middle/bass network found in most guitar amps
    (analytic solution of the circuit, then bilinear transform). */
struct ToneStack
{
    struct Parts { double r1, r2, r3, r4, c1, c2, c3; };

    double B[4] { 1, 0, 0, 0 }, A[4] { 1, 0, 0, 0 }, z[3] { 0, 0, 0 };

    void reset() { z[0] = z[1] = z[2] = 0; }

    void set(double fs, const Parts& p, double t, double m, double l)
    {
        const auto [R1, R2, R3, R4, C1, C2, C3] = p;
        const double C12 = C1 * C2, C13 = C1 * C3, C23 = C2 * C3, C123 = C1 * C2 * C3;

        const double b1 = t * C1 * R1 + m * C3 * R3 + l * (C1 * R2 + C2 * R2) + (C1 * R3 + C2 * R3);
        const double b2 = t * (C12 * R1 * R4 + C13 * R1 * R4) - m * m * (C13 * R3 * R3 + C23 * R3 * R3)
                        + m * (C13 * R1 * R3 + C13 * R3 * R3 + C23 * R3 * R3)
                        + l * (C12 * R1 * R2 + C12 * R2 * R4 + C13 * R2 * R4)
                        + l * m * (C13 * R2 * R3 + C23 * R2 * R3)
                        + (C12 * R1 * R3 + C12 * R3 * R4 + C13 * R3 * R4);
        const double b3 = l * m * C123 * (R1 * R2 * R3 + R2 * R3 * R4) - m * m * C123 * (R1 * R3 * R3 + R3 * R3 * R4)
                        + m * C123 * (R1 * R3 * R3 + R3 * R3 * R4) + t * C123 * R1 * R3 * R4
                        - t * m * C123 * R1 * R3 * R4 + t * l * C123 * R1 * R2 * R4;
        const double a1 = (C1 * R1 + C1 * R3 + C2 * R3 + C2 * R4 + C3 * R4) + m * C3 * R3 + l * (C1 * R2 + C2 * R2);
        const double a2 = m * (C13 * R1 * R3 - C23 * R3 * R4 + C13 * R3 * R3 + C23 * R3 * R3)
                        + l * m * (C13 * R2 * R3 + C23 * R2 * R3) - m * m * (C13 * R3 * R3 + C23 * R3 * R3)
                        + l * (C12 * R2 * R4 + C12 * R1 * R2 + C13 * R2 * R4 + C23 * R2 * R4)
                        + (C12 * R1 * R4 + C13 * R1 * R4 + C12 * R3 * R4 + C12 * R1 * R3 + C13 * R3 * R4 + C23 * R3 * R4);
        const double a3 = l * m * C123 * (R1 * R2 * R3 + R2 * R3 * R4) - m * m * C123 * (R1 * R3 * R3 + R3 * R3 * R4)
                        + m * C123 * (R3 * R3 * R4 + R1 * R3 * R3 - R1 * R3 * R4)
                        + l * C123 * R1 * R2 * R4 + C123 * R1 * R3 * R4;

        const double c = 2 * fs, c2 = c * c, c3 = c2 * c;
        const double a0 = -1 - a1 * c - a2 * c2 - a3 * c3;
        B[0] = (-b1 * c - b2 * c2 - b3 * c3) / a0;
        B[1] = (-b1 * c + b2 * c2 + 3 * b3 * c3) / a0;
        B[2] = (b1 * c + b2 * c2 - 3 * b3 * c3) / a0;
        B[3] = (b1 * c - b2 * c2 + b3 * c3) / a0;
        A[1] = (-3 - a1 * c + a2 * c2 + 3 * a3 * c3) / a0;
        A[2] = (-3 + a1 * c + a2 * c2 - 3 * a3 * c3) / a0;
        A[3] = (-1 + a1 * c - a2 * c2 + a3 * c3) / a0;
    }

    inline double process(double x)
    {
        const double y = B[0] * x + z[0];
        z[0] = B[1] * x - A[1] * y + z[1];
        z[1] = B[2] * x - A[2] * y + z[2];
        z[2] = B[3] * x - A[3] * y;
        return y;
    }
};
}
