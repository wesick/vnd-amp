#pragma once

#include "Circuit.h"
#include <vector>

/** An amplifier taken over from its complete factory drawing, part by part: every resistor,
    capacitor, valve and pot between the input jack and the speaker, two channels included.
    Nothing here is an equaliser set by ear. Tests/FullCircuitReference.cpp solves the same
    drawing the slow and exact way and compares. */
namespace vnd::full
{
/** Resistors, capacitors and coils between nodes (0 is ground), solved with the trapezoidal rule.
    Currents go in, voltages come out. Knobs only change resistors, so the charge in the
    capacitors carries on while they turn. */
template <int Nodes, int Stores, int Ins, int Outs>
class Net
{
public:
    void begin() { for (auto& row : g) for (double& x : row) x = 0; stores = 0; }
    void r(int a, int b, double ohm) { link(a, b, 1.0 / std::max(ohm, 1.0)); }
    void c(int a, int b, double farad, double fs) { store(a, b, 2 * farad * fs, false); }
    void l(int a, int b, double henry, double fs) { store(a, b, 1.0 / (2 * henry * fs), true); }

    void finish(const int (&ins)[Ins], const int (&outs)[Outs])
    {
        // One solution per place where current can enter
        double m[Nodes][Nodes + Stores + Ins] {};
        for (int i = 0; i < Nodes; ++i) for (int j = 0; j < Nodes; ++j) m[i][j] = g[i + 1][j + 1];
        for (int k = 0; k < stores; ++k)
        {
            if (from[k] > 0) m[from[k] - 1][Nodes + k] += 1;
            if (to[k] > 0)   m[to[k] - 1][Nodes + k] -= 1;
        }
        for (int j = 0; j < Ins; ++j) m[ins[j] - 1][Nodes + Stores + j] = 1;
        for (int i = 0; i < Nodes; ++i)
        {
            const double pivot = 1.0 / m[i][i];
            for (double& x : m[i]) x *= pivot;
            for (int k = 0; k < Nodes; ++k)
                if (k != i && m[k][i] != 0)
                {
                    const double f = m[k][i];
                    for (int j = i; j < Nodes + Stores + Ins; ++j) m[k][j] -= f * m[i][j];
                }
        }
        const auto at = [&m](int node, int column) { return node > 0 ? m[node - 1][Nodes + column] : 0.0; };
        for (int k = 0; k < stores; ++k)
        {
            for (int j = 0; j < stores; ++j) ss[k][j] = at(from[k], j) - at(to[k], j);
            for (int j = 0; j < Ins; ++j)    si[k][j] = at(from[k], Stores + j) - at(to[k], Stores + j);
        }
        for (int o = 0; o < Outs; ++o)
        {
            for (int j = 0; j < stores; ++j) os[o][j] = at(outs[o], j);
            for (int j = 0; j < Ins; ++j)    oi[o][j] = at(outs[o], Stores + j);
        }
    }

    void reset() { for (double& x : s) x = 0; }

    /** What the output would be without the currents of this very moment. */
    inline double open(int o) const { double y = 0; for (int k = 0; k < Stores; ++k) y += os[o][k] * s[k]; return y; }
    inline double ohms(int o, int i) const { return oi[o][i]; }

    inline void step(const double (&in)[Ins])
    {
        double v[Stores];
        for (int k = 0; k < Stores; ++k)
        {
            v[k] = 0;
            for (int j = 0; j < Stores; ++j) v[k] += ss[k][j] * s[j];
            for (int j = 0; j < Ins; ++j)    v[k] += si[k][j] * in[j];
        }
        for (int k = 0; k < Stores; ++k) s[k] = coil[k] ? s[k] - 2 * gs[k] * v[k] : 2 * gs[k] * v[k] - s[k];
    }

private:
    void link(int a, int b, double y) { g[a][a] += y; g[b][b] += y; g[a][b] -= y; g[b][a] -= y; }
    void store(int a, int b, double y, bool isCoil)
    {
        link(a, b, y); from[stores] = a; to[stores] = b; gs[stores] = y; coil[stores] = isCoil; ++stores;
    }
    double g[Nodes + 1][Nodes + 1] {}, gs[Stores] {}, s[Stores] {};
    double ss[Stores][Stores] {}, si[Stores][Ins] {}, os[Outs][Stores] {}, oi[Outs][Ins] {};
    int from[Stores] {}, to[Stores] {}, stores = 0;
    bool coil[Stores] {};
};

//==============================================================================
/** 12AX7. Plate: Koren. Grid: the measured fit of Dempwolf and Zoelzer (DAFx 2011). */
inline double plateAmps(double vpk, double vgk)
{
    if (vpk <= 0) return 0;
    const double a = 600.0 * (0.01 + vgk / std::sqrt(300.0 + vpk * vpk));
    const double e = vpk / 600.0 * (a > 300 ? a : std::log1p(std::exp(a)));
    return 2.0 * std::pow(e, 1.4) / 1060.0;
}

inline double gridAmps(double vgk)
{
    const double a = 13.9 * vgk;
    if (a < -40) return 0;
    return 6.06e-4 * std::pow((a > 300 ? a : std::log1p(std::exp(a))) / 13.9, 1.354);
}

/** 12AT7: less gain and far more current. Koren again. */
inline double plateAmpsAT7(double vpk, double vgk)
{
    if (vpk <= 0) return 0;
    const double a = 300.0 * (1.0 / 60.0 + vgk / std::sqrt(300.0 + vpk * vpk));
    const double e = vpk / 300.0 * (a > 300 ? a : std::log1p(std::exp(a)));
    return 2.0 * std::pow(e, 1.35) / 460.0;
}

/** Even table with straight lines in between. Every point carries its slope along. */
struct Table
{
    struct Point { double y, rise; };
    double low = 0, perStep = 1, last = 0;
    std::vector<Point> points;
    template <typename F> void fill(double from, double to, int n, F&& f)
    {
        std::vector<double> y((size_t) n);
        for (int i = 0; i < n; ++i) y[(size_t) i] = f(from + (to - from) * i / (n - 1));
        set(from, to, y);
    }
    void set(double from, double to, const std::vector<double>& y)
    {
        const size_t n = y.size();
        low = from; perStep = (double) (n - 1) / (to - from); last = (double) n - 1.001; points.resize(n);
        for (size_t i = 0; i < n; ++i) points[i] = { y[i], i + 1 < n ? y[i + 1] - y[i] : 0.0 };
    }
    inline double at(double x, double& slope) const
    {
        double p = (x - low) * perStep;
        p = p < 0 ? 0 : p > last ? last : p;
        const int i = (int) p;
        const Point q = points.data()[i];
        slope = q.rise * perStep;
        return q.y + (p - i) * q.rise;
    }
    inline double at(double x) const { double s; return at(x, s); }
};

/** The two curves of the valve, quick to look up and with their slopes. */
struct Triode
{
    Table power, grid, knee;
    Triode()
    {
        knee.fill(-30, 30, 6001, [](double a) { return std::log1p(std::exp(a)); });
        power.fill(0, 8, 16001, [](double e) { return 2.0 * std::pow(e, 1.4) / 1060.0; });
        grid.fill(-1.5, 12, 5401, gridAmps);
    }
    /** x: grid to cathode, y: plate to cathode. */
    inline double plate(double x, double y, double& dx, double& dy) const
    {
        if (y <= 0) { dx = 0; dy = 1e-6; return y * 1e-6; }
        const double root = 1 / std::sqrt(300.0 + y * y), a = 600.0 * (0.01 + x * root);
        double soft = a, on = 1;
        if (a < -30) { dx = dy = 0; return 0; }
        if (a < 30) soft = knee.at(a, on);
        double slope;
        const double i = power.at(y * (1 / 600.0) * soft, slope);
        dx = slope * y * on * root;
        dy = slope * (soft * (1 / 600.0) - y * y * x * on * root * root * root);
        return i;
    }
};

/** What one valve in the drawing is wired to: its supply through the plate resistor, and its cathode. */
struct Valve
{
    double idle = 0, cathode = 0, plateVolts = 0, cathodeR;
    Valve(double supply, double plateR, double rk) : cathodeR(rk)
    {
        double lo = 0, hi = supply / plateR;
        for (int k = 0; k < 60; ++k) { const double i = 0.5 * (lo + hi); (plateAmps(supply - i * (plateR + rk), -i * rk) > i ? lo : hi) = i; }
        idle = lo; cathode = idle * rk; plateVolts = supply - idle * plateR;
    }
};

/** One valve working: grid, plate and cathode settle together, with the capacitance from plate to
    grid that darkens a stage while it amplifies and lets go when it clips. */
class Stage
{
public:
    double gridOut = 0, plateOut = 0;      // currents drawn from the two nodes, as changes from idle

    void reset() { started = false; }
    /** neighbour: how firmly a resting valve on the same cathode resistor holds it, 1/ohm. cathodeR is then twice the real one. */
    void set(const Valve& v, double bypass, double fs, double neighbour = 0)
    {
        valve = &v;
        const double gk = 2 * bypass * fs, held = neighbour > 0 ? 2 / v.cathodeR + neighbour : 1 / v.cathodeR;
        rk = 1 / (held + gk); lift = v.cathode * (held - 1 / v.cathodeR); capK = gk; capM = 2 * 1.7e-12 * fs;
        if (! started)
        {
            x = xWas = -v.cathode; y = yWas = v.plateVolts - v.cathode;
            storeK = gk * v.cathode; storeM = -capM * v.plateVolts; started = true;
        }
    }

    /** Open voltages and resistances of the two nodes: g grid, p plate, gp and pg what one does to the other. */
    inline void settle(const Triode& t, double openG, double openP, double zg, double zp, double zgp = 0, double zpg = 0)
    {
        double ig = 0, ip = 0, vk = 0, vg = 0, vp = 0, cross = 0;
        const double xNow = x, yNow = y;
        x += 0.9 * (x - xWas); y = std::max(y + 0.9 * (y - yWas), 0.0); xWas = xNow; yWas = yNow;
        openP += valve->plateVolts;
        for (int n = 0; n < 24; ++n)
        {
            double igx, ipx, ipy;
            ig = t.grid.at(x, igx); ip = t.plate(x, y, ipx, ipy);
            vk = rk * (ip + ig + lift + storeK); vg = x + vk; vp = y + vk;
            cross = capM * (vg - vp) - storeM;
            const double a = ig + cross, b = ip - cross - valve->idle;
            const double r1 = vg - openG + zg * a + zgp * b, r2 = vp - openP + zpg * a + zp * b;
            const double kx = rk * (ipx + igx), ky = rk * ipy, ax = igx + capM, bx = ipx - capM, by = ipy + capM;
            const double j11 = 1 + kx + zg * ax + zgp * bx, j12 = ky - zg * capM + zgp * by;
            const double j21 = kx + zpg * ax + zp * bx, j22 = 1 + ky - zpg * capM + zp * by;
            const double det = 1 / (j11 * j22 - j12 * j21), dx = (r1 * j22 - r2 * j12) * det, dy = (r2 * j11 - r1 * j21) * det;
            x -= std::clamp(dx, -8.0, 2.0); y = std::max(y - std::clamp(dy, -80.0, 80.0), -5.0);
            // Everything else takes the same last step
            gridOut = a - ax * dx + capM * dy; plateOut = b - bx * dx - by * dy;
            vk -= kx * dx + ky * dy; vg -= dx; vp -= dy;
            if (std::abs(dx) < 5.0e-4 && std::abs(dy) < 5.0e-2) break;      // each step squares the error: the next would be nothing
        }
        storeK = 2 * capK * vk - storeK;
        storeM = 2 * capM * (vg - vp) - storeM;
    }

private:
    const Valve* valve = nullptr;
    double x = 0, y = 0, xWas = 0, yWas = 0, rk = 1, lift = 0, capK = 0, capM = 0, storeK = 0, storeM = 0;
    bool started = false;
};

//==============================================================================
/** Long tail phase inverter: what reaches the two output grids for a difference between its inputs. */
struct Inverter
{
    Table a, b;
    /** tail: under the 470 ohm. stopper: what the grid current of the driven half has to come through. */
    Inverter(double supply, double ra, double rb, double tail = 14.7e3, double stopper = 100e3, double (*amps)(double, double) = plateAmps)
    {
        constexpr double rk = 470, leak = 220e3;
        const double firstStopper = stopper;
        const auto solve = [&](double ga, double gb, double pa, double pb, double ia0, double ib0, double la, double lb, double& ia, double& ib)
        {
            const auto both = [&](double vk)
            {
                const auto one = [&](double g, double p, double i0, double load, double stopper)
                {
                    double x = g - vk;
                    for (int m = 0; m < 30 && stopper > 0; ++m)
                    {
                        const double i = gridAmps(x), s = (gridAmps(x + 1e-4) - i) / 1e-4, move = (x + stopper * i - (g - vk)) / (1 + stopper * s);
                        x -= move; if (std::abs(move) < 1e-7) break;
                    }
                    return crossing([&](double i) { return amps(p - (i - i0) * load - vk, x) - i; }, 0, 20e-3, 1e-15);
                };
                ia = one(ga, pa, ia0, la, firstStopper); ib = one(gb, pb, ib0, lb, 0);
                return (ia + ib) * (rk + tail) - vk;
            };
            both(crossing(both, 0, 250, 1e-11));
        };
        // Idle: the grids hang on the junction between the 470 ohm and the tail
        double ia = 0, ib = 0;
        crossing([&](double sum) { solve(sum * tail, sum * tail, supply, supply, 0, 0, ra, rb, ia, ib); return ia + ib - sum; }, 0, 10e-3, 1e-15);
        const double ia0 = ia, ib0 = ib, g = (ia + ib) * tail, pa = supply - ia * ra, pb = supply - ib * rb;
        const double la = ra * leak / (ra + leak), lb = rb * leak / (rb + leak);
        std::vector<double> other;
        a.fill(-60, 60, 2401, [&](double e)
        {
            solve(g + e, g, pa, pb, ia0, ib0, la, lb, ia, ib);
            other.push_back(-(ib - ib0) * lb);
            return -(ia - ia0) * la;
        });
        b.set(-60, 60, other);
    }

private:
    /** Where a falling curve crosses zero (the ITP method: sure as halving the distance, and several times quicker). */
    template <typename F> static double crossing(F&& f, double lo, double hi, double near)
    {
        double yl = f(lo), yh = f(hi);
        if (yl <= 0) return lo;
        if (yh >= 0) return hi;
        const double k = 0.2 / (hi - lo);
        double reach = near * std::exp2(std::ceil(std::log2((hi - lo) / (2 * near))) + 1);
        for (int n = 0; n < 90 && hi - lo > 2 * near; ++n, reach *= 0.5)
        {
            const double half = 0.5 * (lo + hi), room = reach - 0.5 * (hi - lo), guess = (yl * hi - yh * lo) / (yl - yh);
            const double side = half > guess ? 1 : -1, step = k * (hi - lo) * (hi - lo);
            const double t = step <= std::abs(half - guess) ? guess + side * step : half;
            const double x = std::abs(t - half) <= room ? t : half - side * std::max(room, 0.0), y = f(x);
            if (y > 0) { lo = x; yl = y; } else if (y < 0) { hi = x; yh = y; } else return x;
        }
        return 0.5 * (lo + hi);
    }
};

/** Output pentode: Koren, split into what the grid does and what the plate does. */
struct Pentode
{
    double kvb, supply, bias, load, ex, toSpeaker, idle;
    Table grid, hold;      // current per volt on the grid; the grid itself stops shortly above zero
    Pentode(double mu, double exIn, double kg1, double kp, double kvbIn, double supplyIn, double screen, double idleIn, double loadIn, double toSpeakerIn)
        : kvb(kvbIn), supply(supplyIn), load(loadIn), ex(exIn), toSpeaker(toSpeakerIn), idle(idleIn)
    {
        const auto amps = [&](double g)
        {
            const double a = kp * (1 / mu + g / screen);
            return 2 * std::pow(screen / kp * (a > 300 ? a : std::log1p(std::exp(a))), exIn) / kg1;
        };
        double lo = -120, hi = 0;
        for (int k = 0; k < 60; ++k) { const double g = 0.5 * (lo + hi); (amps(g) * std::atan(supply / kvb) < idleIn ? lo : hi) = g; }
        bias = lo;
        grid.fill(-220, 12, 4641, amps);
        hold.fill(-240, 160, 8001, [](double g) { const double a = g / 1.2; return g - 0.93 * (a > 300 ? g : 1.2 * std::log1p(std::exp(a))); });
    }
};

inline const Pentode& getPentode(int valve)
{
    // Biased cold, as this amplifier leaves the factory: the plain fixed supply, no trimmer
    static const Pentode sixl6(8.7, 1.35, 1460, 48, 12, 490, 480, 0.020, 1000, 1 / 7.9);
    static const Pentode el34 (11.0, 1.35, 650, 60, 24, 480, 470, 0.030, 1000, 1 / 7.9);
    static const Pentode el84 (21.3, 1.24, 402, 111, 18, 340, 320, 0.030, 2000, 1 / 5.6);
    return valve == EL34 ? el34 : valve == EL84 ? el84 : sixl6;
}

//==============================================================================
/** All the curves, solved once. */
struct Parts
{
    static constexpr double k = 1e3;
    //                supply  plate  cathode
    const Valve v1a { 280, 220*k, 1820 };
    const Valve v1b { 280, 100*k, 1820 };
    const Valve v2a { 280, 100*k, 39*k };       // the cold clipper
    const Valve v2b { 300, 220*k, 1820 };
    const Valve v5b { 300, 220*k, 2200 };
    const Valve v5a { 300, 100*k, 2200 };       // holds itself back through 1 M
    const Valve v3a { 300,  68*k, 3300 };       // drives the inverter
    const Triode triode;
    const Inverter inverter { 440, 82*k, 100*k };
};

inline const Parts& getParts() { static const Parts p; return p; }

/** Part of the track an audio pot has covered. middle: how much at half a turn. */
inline double audioPot(double knob, double middle)
{
    const double base = std::pow((1 - middle) / middle, 2.0);
    return (std::pow(base, std::clamp(knob / 10.0, 0.0, 1.0)) - 1) / (base - 1);
}

/** Inverter, output valves, speaker and supply: the power amplifier as one circuit, with or without feedback. */
class PowerStage
{
public:
    void reset() { speaker.reset(); feedback.reset(); shiftA = shiftB = volts = 0; rail = 1; }

    /** res and pres: what RESONANCE and PRESENCE put in the feedback, ohm. peakOhm: how freely the speaker booms at its resonance. */
    void set(double fs, const Pentode& valves, const Inverter& phases, bool closed, double res, double pres, double peakOhm = 34)
    {
        constexpr double k = 1e3, u = 1e-6, n = 1e-9;
        connect(fs, valves, phases, 105, 2.4 * peakOhm / 34, peakOhm); loop = closed ? 1 : 0; feedOhm = 39*k;

        // From the speaker back into the inverter: 39 k, then RESONANCE, then PRESENCE
        feedback.begin();
        feedback.r(1, 0, 39*k); feedback.r(1, 2, res + 20); feedback.c(1, 2, 6.8*n, fs);
        feedback.c(2, 3, 133*n, fs); feedback.r(3, 0, pres + 20);
        feedback.c(2, 4, 22*u, fs); feedback.r(4, 0, 4.7*k);
        feedback.finish({ 1 }, { 4 });
    }

    /** An open back with two speakers, and feedback through two plain resistors. */
    void setPlain(double fs, const Pentode& valves, const Inverter& phases, double from, double toGround)
    {
        connect(fs, valves, phases, 90, 1.8, 30); loop = 1; feedOhm = from;
        feedback.begin();
        feedback.r(1, 0, from); feedback.r(1, 0, toGround);
        for (int node : { 2, 3, 4 }) feedback.r(node, 0, 1);
        feedback.finish({ 1 }, { 1 });
    }

    /** Inverter, output pair, speaker and feedback, all at once. */
    inline double process(double g)
    {
        const auto& t = *pentode;
        const double fbOpen = feedback.open(0), fbPer = loop * feedback.ohms(0, 0) * t.toSpeaker / feedOhm;
        const double open = speaker.open(0), z = speaker.ohms(0, 0), B = t.supply * rail, railPow = 1 + t.ex * (rail - 1), kv = 1 / t.kvb, perRail = 1 / rail;
        double v = volts, amps = 0, total = 0, ua = 0, ub = 0;
        for (int n = 0; n < 12; ++n)
        {
            double sa, sb, ha, hb, ka, kb;
            const double e = g - (fbOpen + fbPer * v);
            ua = inverter->a.at(e, sa); ub = inverter->b.at(e, sb);
            const double ga = t.hold.at(t.bias + ua - shiftA, ha), gb = t.hold.at(t.bias + ub - shiftB, hb);
            const double ia = railPow * t.grid.at(ga * perRail, ka), ib = railPow * t.grid.at(gb * perRail, kb);
            const double xa = std::max(0.0, B + v) * kv, xb = std::max(0.0, B - v) * kv, aa = std::atan(xa), ab = std::atan(xb);
            // The half driven by the first plate pulls the speaker down: feedback then opposes the input
            amps = ib * ab - ia * aa; total = ib * ab + ia * aa;
            // Diodes to ground on the plates catch what the transformer throws back above the supply
            const double under = std::max(0.0, -(B + v)), over = std::max(0.0, v - B), caught = (under - over) / 150.0;
            amps += caught;
            const double chain = -fbPer * railPow * perRail;
            const double slope = chain * (kb * hb * sb * ab - ka * ha * sa * aa) - (ib / (1 + xb * xb) * (xb > 0) + ia / (1 + xa * xa) * (xa > 0)) * kv - (under + over > 0 ? 1 / 150.0 : 0.0);
            const double move = (v - open - z * amps) / (1 - z * std::min(slope, 0.0));
            v -= std::clamp(move, -150.0, 150.0);
            amps -= slope * move;
            if (std::abs(move) < 1.0e-2) break;
        }
        volts = v;
        speaker.step({ amps });
        if (loop > 0) feedback.step({ v * t.toSpeaker / feedOhm });
        const auto follow = [&](double& shift, double u)
        {
            const double over = t.bias + u - shift;
            shift += over > 0 ? shiftUp * over : -shiftDown * shift;
        };
        follow(shiftA, ua); follow(shiftB, ub);
        // Mains supply: about 80 ohm and 82 uF for each pair
        rail += dt / 82e-6 * ((1 - rail) / 80 - (total - 2 * t.idle) / t.supply);
        return v * t.toSpeaker;
    }

private:
    void connect(double fs, const Pentode& valves, const Inverter& phases, double resonance, double q, double peakOhm)
    {
        constexpr double k = 1e3, n = 1e-9;
        dt = 1 / fs; pentode = &valves; inverter = &phases;

        // The speakers, seen from the plates: voice coil, its lossy inductance, the cone on its spring
        const double up = pentode->load / 8, f0 = 2 * pi * resonance, rm = peakOhm * up;
        speaker.begin();
        speaker.r(1, 2, 6.4 * up); speaker.l(2, 3, 0.35e-3 * up, fs); speaker.l(3, 4, 0.75e-3 * up, fs); speaker.r(3, 4, 14 * up);
        speaker.r(4, 0, rm); speaker.l(4, 0, rm / (q * f0), fs); speaker.c(4, 0, q / (rm * f0), fs);
        speaker.l(1, 0, 14, fs);                    // the transformer itself
        speaker.finish({ 1 }, { 1 });

        shiftUp = dt / (37*k * 47*n); shiftDown = dt / (257*k * 47*n);
    }

    double feedOhm = 39e3;
    double dt = 1.0 / 384000, shiftA = 0, shiftB = 0, shiftUp = 0, shiftDown = 0, volts = 0, rail = 1, loop = 1;
    const Pentode* pentode = nullptr;
    const Inverter* inverter = nullptr;
    Net<4, 5, 1, 1> speaker; Net<4, 3, 1, 1> feedback;
};

class Amp
{
public:
    static void warmUp() { getParts(); for (int v : { EL34, V6L6, EL84 }) getPentode(v); }

    void reset()
    {
        input.reset(); pre.reset(); second.reset(); third.reset(); fourth.reset(); tone.reset();
        recovery.reset(); driver.reset(); power.reset(); plainLow.reset(); colour.reset();
        for (auto* s : { &s1a, &s1b, &s2a, &s2b, &s5b, &s5a, &s3a }) s->reset();
        drive = 0;
    }

    void set(double fs, bool lead, int valve, double preGain, double low, double mid, double high, double presence, double resonance, double post)
    {
        constexpr double k = 1e3, M = 1e6, u = 1e-6, n = 1e-9, p = 1e-12, wire = 9.6*p;     // grid to cathode and wiring
        plain = valve == valveOff; pentode = &getPentode(valve);

        const auto& v = getParts();
        s1a.set(v.v1a, 1*u, fs); s1b.set(v.v1b, lead ? 1*u : 23*u, fs); s2a.set(v.v2a, 0, fs); s2b.set(v.v2b, 1*u, fs);
        s5b.set(v.v5b, 0, fs); s5a.set(v.v5a, 0, fs); s3a.set(v.v3a, 4.7*n, fs);

        // Jack: 22 k, 39 pF to ground, 100 nF, 1 M, 68 k into the first grid
        input.begin();
        input.r(1, 0, 22*k); input.c(1, 0, 39*p, fs); input.c(1, 2, 100*n, fs); input.r(2, 0, 1*M); input.r(2, 3, 68*k); input.c(3, 0, wire, fs);
        input.finish({ 1, 3 }, { 3 });

        // First plate to second grid, each channel with its own way through and its own pot
        const double turn = audioPot(preGain, 0.05);
        pre.begin();
        pre.r(1, 0, 220*k); pre.c(1, 2, 22*n, fs);
        if (lead)
        {
            pre.r(2, 3, 470*k); pre.c(2, 3, 2.2*n, fs); pre.r(3, 0, 1*M);
            pre.r(3, 4, 1*M); pre.c(3, 4, 1*n, fs);
            pre.r(6, 0, 1*M); pre.c(6, 0, 1*p, fs);
        }
        else        // with its CRUNCH button in
        {
            pre.r(2, 6, 2.2*M); pre.c(2, 6, 470*p, fs); pre.r(6, 3, 1*M); pre.c(6, 3, 470*p, fs);
            pre.c(3, 4, 180*p, fs);
        }
        pre.r(3, 4, 1*M * (1 - turn) + 50); pre.r(4, 0, 1*M * turn + 50);
        pre.r(4, 5, 470*k); pre.c(5, 0, wire, fs);
        pre.finish({ 1, 5 }, { 1, 5 });

        second.begin();
        second.r(1, 0, 100*k); second.c(1, 2, 22*n, fs); second.r(2, 3, 470*k); second.r(3, 0, 1*M); second.c(3, 0, wire, fs);
        if (! lead) second.r(3, 0, 220*k);
        second.finish({ 1, 3 }, { 1, 3 });

        third.begin();
        third.r(1, 0, 100*k); third.c(1, 2, 22*n, fs); third.c(2, 0, 1*n, fs); third.r(2, 0, 330*k); third.r(2, 3, 220*k); third.c(3, 0, wire, fs);
        third.finish({ 1, 3 }, { 1, 3 });

        fourth.begin();
        fourth.r(1, 0, 220*k); fourth.r(1, 2, 1*M); fourth.c(2, 3, 22*n, fs); fourth.r(3, 0, 100*k); fourth.c(3, 0, wire, fs);
        fourth.finish({ 1, 3 }, { 1, 3 });

        // The last two valves with everything that ties them together, 470 k into 33 k, the tone
        // controls and POST. The other channel's POST pot hangs on as well
        const double t = std::clamp(high / 10, 0.0, 1.0), m = std::clamp(mid / 10, 0.0, 1.0), b = audioPot(low, 0.05), vol = audioPot(post, 0.10);
        tone.begin();
        tone.r(12, 0, 220*k); tone.r(12, 13, 1*M); tone.c(13, 14, 22*n, fs); tone.r(14, 0, 1*M); tone.r(14, 2, 1*M); tone.c(14, 0, wire, fs);
        tone.r(1, 0, 100*k); tone.c(1, 2, 22*n, fs); tone.r(2, 3, 470*k); tone.r(3, 0, 33*k);
        tone.c(3, 4, 10*n, fs); tone.r(4, 0, 47*k);
        tone.c(3, 5, 570*p, fs); tone.r(3, 6, 47*k);
        tone.r(5, 7, 250*k * (1 - t) + 50); tone.r(7, 8, 250*k * t + 50);
        tone.c(6, 8, 22*n, fs); tone.r(8, 9, 1*M * b + 50);
        tone.r(9, 0, 47*k); tone.r(9, 10, 50*k * (1 - m) + 50); tone.r(10, 0, 50*k * m + 50); tone.c(6, 10, 22*n, fs);
        tone.r(7, 0, 1*M);
        tone.r(7, 11, 1*M * (1 - vol) + 50); tone.r(11, 0, 1*M * vol + 1);
        tone.c(11, 15, 22*n, fs); tone.r(15, 0, 2.2*M); tone.c(15, 0, 12*p, fs);
        tone.finish({ 12, 14, 1 }, { 12, 14, 1, 15 });

        // Follower and effects loop pass it on; its low impedance meets the bare grid of the driver
        recovery.begin();
        recovery.r(1, 0, followerOhm); recovery.c(1, 2, 330*n, fs); recovery.r(2, 0, 100*k); recovery.c(2, 3, 330*n, fs); recovery.r(3, 0, 68.75*k);
        recovery.c(3, 4, 47*n, fs); recovery.r(4, 0, 1*M); recovery.c(4, 0, wire, fs);
        recovery.finish({ 1, 4 }, { 4 });
        driver.begin();
        driver.r(1, 0, 68*k); driver.c(1, 2, 22*n, fs); driver.r(2, 0, 580*k);
        driver.finish({ 1 }, { 1, 2 });

        // The audio pot of the drawing leaves PRESENCE asleep up to 8 and wakes it with a jump: same two ends
        // here, but an even way
        power.set(fs, *pentode, v.inverter, true, 1*M * audioPot(resonance, 0.05), 10*k * std::pow(1 - std::clamp(presence / 10, 0.0, 1.0), 1.6));
        plainLow.setCutoff(fs, 15000);

        // Other valves in the sockets: their own family colour, and evened out in loudness
        coloured = plain || pentode != &getPentode(V6L6);
        if (coloured) colour.set(fs, valve);
        // POST turns up the whole amplifier. Most of that is wanted as drive, not as a jump in level
        static const double loud[11] { -30, -18.8, -10.7, -5.0, 0, 4.5, 8.8, 12.1, 13.9, 14.7, 15.1 };
        const double at = std::clamp(post, 0.0, 9.999), part = at - std::floor(at);
        const double rise = loud[(int) at] + part * (loud[(int) at + 1] - loud[(int) at]);
        const double other = plain ? 0 : ! coloured ? 0 : valve == EL84 ? -3.0 : -1.2;
        out = dbToGain(other - 3.0 - 0.6 * rise);
    }

    inline double process(double x)
    {
        const auto& p = getParts();
        const auto& t = p.triode;
        const double in = x / 22e3;
        s1a.settle(t, input.open(0) + input.ohms(0, 0) * in, pre.open(0), input.ohms(0, 1), pre.ohms(0, 0));
        input.step({ in, -s1a.gridOut });
        const auto link = [&t](auto& net, Stage& before, Stage& stage, auto& next)
        {
            stage.settle(t, net.open(1) - net.ohms(1, 0) * before.plateOut, next.open(0), net.ohms(1, 1), next.ohms(0, 0));
            net.step({ -before.plateOut, -stage.gridOut });
        };
        link(pre, s1a, s1b, second);
        link(second, s1b, s2a, third);
        link(third, s2a, s2b, fourth);
        link(fourth, s2b, s5b, tone);
        const double from = -s5b.plateOut;
        s5a.settle(t, tone.open(1) + tone.ohms(1, 0) * from, tone.open(2) + tone.ohms(2, 0) * from,
                   tone.ohms(1, 1), tone.ohms(2, 2), tone.ohms(1, 2), tone.ohms(2, 1));
        const double wiper = tone.open(3) + tone.ohms(3, 0) * from - tone.ohms(3, 1) * s5a.gridOut - tone.ohms(3, 2) * s5a.plateOut;
        tone.step({ from, -s5a.gridOut, -s5a.plateOut });

        const double loop = 0.888 * wiper / followerOhm;
        s3a.settle(t, recovery.open(0) + recovery.ohms(0, 0) * loop, driver.open(0), recovery.ohms(0, 1), driver.ohms(0, 0));
        recovery.step({ loop, -s3a.gridOut });
        const double g = driver.open(1) - driver.ohms(1, 0) * s3a.plateOut;
        driver.step({ -s3a.plateOut });
        drive = std::max(drive, std::abs(g));
        inverterVolts = g;
        const double y = (plain ? plainLow.low(g / std::pow(1 + std::pow(std::abs(g) / 5.0, 6.0), 1 / 6.0)) * plainLevel : power.process(g) * level) * out;
        return coloured ? colour.process(y) : y;
    }

    double drive = 0, inverterVolts = 0;       // volts into the inverter, for the measurements

private:
    static constexpr double level = 1.0 / 45, plainLevel = 0.28, followerOhm = 620;
    double out = 1;
    bool plain = false, coloured = false;
    const Pentode* pentode = nullptr;
    Net<3, 3, 2, 1> input; Net<6, 5, 2, 2> pre; Net<3, 2, 2, 2> second; Net<3, 3, 2, 2> third; Net<3, 2, 2, 2> fourth;
    Net<15, 9, 3, 4> tone; Net<4, 4, 2, 1> recovery; Net<2, 1, 1, 2> driver;
    PowerStage power;
    Stage s1a, s1b, s2a, s2b, s5b, s5a, s3a;
    OnePole plainLow;
    ValveVoice colour;
};
}
