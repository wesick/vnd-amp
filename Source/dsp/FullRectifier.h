#pragma once

#include "FullCircuit.h"

/** The high gain channel of the American two channel head of 1993, in its modern setting, from the service
    drawing (preamp "RF-1F"): no feedback around the output valves, PRESENCE right after the tone controls.
    The drawing does not say how the pots travel; GAIN, BASS and MASTER are taken as audio pots.
    Tests/FullCircuitReference.cpp solves the same drawing exactly and compares. */
namespace vnd::full
{
/** A gain stage with a cathode follower sitting straight on its plate. When the plate swings up, the grid of the
    follower starts to draw current from it: the two have to be solved as one. */
class Followed
{
public:
    double gridOut = 0, followerOut = 0;       // out of the grid node, and into the load, as changes from idle

    struct Wiring
    {
        Valve gain;
        double plateR, supply, idle = 0, cathode = 0;
        Wiring(double b, double rp, double rk, double load) : gain(b, rp, rk), plateR(rp), supply(b)
        {
            double lo = 0, hi = b / load;
            for (int k = 0; k < 60; ++k) { const double i = 0.5 * (lo + hi); (plateAmps(b - i * load, gain.plateVolts - i * load) > i ? lo : hi) = i; }
            idle = lo; cathode = lo * load;
        }
    };

    void reset() { started = false; }
    void set(const Wiring& w, double bypass, double fs)
    {
        wires = &w;
        const double gk = 2 * bypass * fs;
        rk = 1 / (1 / w.gain.cathodeR + gk); capK = gk; capM = 2 * 1.7e-12 * fs;
        if (! started)
        {
            x = xWas = -w.gain.cathode; y = yWas = w.gain.plateVolts - w.gain.cathode; z = zWas = w.gain.plateVolts - w.cathode;
            storeK = gk * w.gain.cathode; storeM = -capM * w.gain.plateVolts; started = true;
        }
    }

    /** Open voltage and resistance of the grid node and of the load at the follower's cathode. */
    inline void settle(const Triode& t, double openG, double zg, double openL, double zl)
    {
        const auto& w = *wires;
        const double xNow = x, yNow = y, zNow = z, R = w.plateR;
        x += 0.9 * (x - xWas); y = std::max(y + 0.9 * (y - yWas), 0.0); z += 0.9 * (z - zWas); xWas = xNow; yWas = yNow; zWas = zNow;
        double vk = 0, vg = 0, vp = 0;
        for (int n = 0; n < 30; ++n)
        {
            double igx, ipx, ipy, hz, qz, qy;
            const double ig = t.grid.at(x, igx), ip = t.plate(x, y, ipx, ipy);
            vk = rk * (ip + ig + storeK); vg = x + vk; vp = y + vk;
            const double cross = capM * (vg - vp) - storeM, vc = vp - z;
            const double ih = t.grid.at(z, hz), iq = t.plate(z, w.supply - vc, qz, qy);
            const double a = ig + cross, load = iq + ih - w.idle;
            const double r1 = vg - openG + zg * a, r2 = vp - w.gain.plateVolts + R * (ip - cross - w.gain.idle + ih), r3 = vc - w.cathode - openL - zl * load;
            const double kx = rk * (ipx + igx), ky = rk * ipy, tied = 1 + zl * qy;
            const double a11 = 1 + kx + zg * (igx + capM), a12 = ky - zg * capM;
            const double a21 = kx + R * (ipx - capM), a22 = 1 + ky + R * (ipy + capM), a23 = R * hz;
            const double a31 = kx * tied, a32 = (1 + ky) * tied, a33 = -tied - zl * (qz + hz);
            const double c1 = a22 * a33 - a23 * a32, c2 = a21 * a33 - a23 * a31, c3 = a21 * a32 - a22 * a31, det = 1 / (a11 * c1 - a12 * c2);
            const double dx = (r1 * c1 - a12 * (r2 * a33 - a23 * r3)) * det;
            const double dy = (a11 * (r2 * a33 - a23 * r3) - r1 * c2) * det;
            const double dz = (a11 * (a22 * r3 - a32 * r2) - a12 * (a21 * r3 - a31 * r2) + r1 * c3) * det;
            x -= std::clamp(dx, -8.0, 2.0); y = std::max(y - std::clamp(dy, -80.0, 80.0), -5.0); z -= std::clamp(dz, -8.0, 3.0);
            gridOut = a - (igx + capM) * dx + capM * dy;
            const double dvc = kx * dx + (1 + ky) * dy - dz;
            followerOut = load - (qz + hz) * dz + qy * dvc;
            vk -= kx * dx + ky * dy; vg = x + vk; vp = y + vk;
            if (std::abs(dx) < 5.0e-4 && std::abs(dy) < 5.0e-2 && std::abs(dz) < 5.0e-4) break;
        }
        storeK = 2 * capK * vk - storeK;
        storeM = 2 * capM * (vg - vp) - storeM;
    }

private:
    const Wiring* wires = nullptr;
    double x = 0, y = 0, z = 0, xWas = 0, yWas = 0, zWas = 0, rk = 1, capK = 0, capM = 0, storeK = 0, storeM = 0;
    bool started = false;
};

struct RectifierParts
{
    static constexpr double k = 1e3;
    const Valve v1a { 402, 220*k, 1800 };
    const Valve v2a { 406, 100*k, 1800 };
    const Valve v2b { 406, 100*k, 39*k };       // the cold clipper
    const Followed::Wiring v3 { 422, 220*k, 1800, 100*k };
    const Inverter inverter { 422, 82*k, 90*k };
    // 460 V on the plates and a cold, fixed bias
    const Pentode sixl6 { 8.7, 1.35, 1460, 48, 12, 460, 454, 0.024, 1000, 1 / 7.9 };
    const Pentode el34  { 11.0, 1.35, 650, 60, 24, 460, 454, 0.030, 1000, 1 / 7.9 };
};

inline const RectifierParts& getRectifierParts() { static const RectifierParts p; return p; }

class Rectifier
{
public:
    static void warmUp() { getParts(); getRectifierParts(); getPentode(EL84); }

    void reset()
    {
        input.reset(); pre.reset(); second.reset(); third.reset(); tone.reset();
        for (auto* s : { &s1a, &s2a, &s2b }) s->reset();
        s3.reset(); power.reset(); plates.reset(); plainLow.reset(); colour.reset();
    }

    void set(double fs, int valve, double gain, double bass, double mid, double treble, double presence, double master)
    {
        constexpr double k = 1e3, M = 1e6, u = 1e-6, n = 1e-9, p = 1e-12, wire = 9.6*p;
        const auto& v = getRectifierParts();
        plain = valve == valveOff; coloured = plain || valve == EL34 || valve == EL84;
        s1a.set(v.v1a, 1*u, fs); s2a.set(v.v2a, 1*u, fs); s2b.set(v.v2b, 0, fs); s3.set(v.v3, 1*u, fs);

        input.begin();
        input.r(1, 0, sourceOhm); input.r(1, 0, 1*M); input.c(1, 0, wire, fs);
        input.finish({ 1 }, { 1 });

        const double turn = audioPot(gain, 0.10);
        pre.begin();
        pre.r(1, 0, 220*k); pre.c(1, 2, 20*n, fs); pre.r(2, 0, 2.2*M);
        pre.r(2, 3, 680*k); pre.r(2, 3, 2.2*M); pre.c(2, 3, 2*n + 82*p, fs);
        pre.r(3, 4, 1*M * (1 - turn) + 50); pre.r(4, 0, 1*M * turn + 50); pre.c(3, 4, 1*n, fs);
        pre.r(4, 5, 470*k); pre.c(5, 0, 20*p + wire, fs);
        pre.finish({ 1, 5 }, { 1, 5 });

        second.begin();
        second.r(1, 0, 100*k); second.c(1, 2, 20*n, fs); second.r(2, 3, 470*k); second.r(3, 0, 1*M); second.c(3, 0, wire, fs);
        second.finish({ 1, 3 }, { 1, 3 });

        third.begin();
        third.r(1, 0, 100*k); third.c(1, 0, 1*n, fs); third.c(1, 2, 20*n, fs); third.r(2, 0, 330*k); third.r(2, 3, 220*k); third.c(3, 0, wire, fs);
        third.finish({ 1, 3 }, { 1, 3 });

        // Follower, tone controls, PRESENCE, MASTER and the grid of the inverter
        const double t = std::clamp(treble / 10, 0.0, 1.0), m = std::clamp(mid / 10, 0.0, 1.0), b = audioPot(bass, 0.10), vol = audioPot(master, 0.10);
        tone.begin();
        tone.r(1, 0, 100*k); tone.r(1, 0, 1.05*M);          // the other channel's controls hang on through 1 M
        tone.c(1, 2, 680*p, fs); tone.r(1, 5, 47*k);
        tone.r(2, 3, 250*k * (1 - t) + 50); tone.r(3, 4, 250*k * t + 50);
        tone.c(5, 4, 20*n, fs); tone.r(4, 6, 1*M * b + 50);
        tone.r(6, 7, 25*k * (1 - m) + 50); tone.r(7, 0, 25*k * m + 50); tone.c(5, 7, 20*n, fs);
        tone.r(3, 8, 22*k + 25*k * std::clamp(presence / 10, 0.0, 1.0)); tone.c(8, 0, 3*n, fs);
        tone.r(3, 9, 1*M * (1 - vol) + 50); tone.r(9, 0, 1*M * vol + 1);
        tone.c(9, 10, 20*n, fs); tone.r(10, 0, gridLeak); tone.c(10, 0, 58*p, fs);      // with the inverter's own capacitance
        tone.finish({ 1 }, { 1, 10 });

        plates.setCutoff(fs, 17000);        // 120 pF across each plate resistor and 75 pF between the plates
        plainLow.setCutoff(fs, 15000);
        power.set(fs, valve == EL34 ? v.el34 : valve == EL84 ? getPentode(EL84) : v.sixl6, v.inverter, false, 0, 0, 16);       // a cabinet that booms half as much as the open one of the plexi days
        if (coloured) colour.set(fs, valve);
        makeUp(master, valve);
    }

    inline double process(double x)
    {
        const auto& t = getParts().triode;
        const double in = x / sourceOhm;
        s1a.settle(t, input.open(0) + input.ohms(0, 0) * in, pre.open(0), input.ohms(0, 0), pre.ohms(0, 0));
        input.step({ in - s1a.gridOut });
        const auto link = [&t](auto& net, Stage& before, Stage& stage, auto& next)
        {
            stage.settle(t, net.open(1) - net.ohms(1, 0) * before.plateOut, next.open(0), net.ohms(1, 1), next.ohms(0, 0));
            net.step({ -before.plateOut, -stage.gridOut });
        };
        link(pre, s1a, s2a, second);
        link(second, s2a, s2b, third);
        s3.settle(t, third.open(1) - third.ohms(1, 0) * s2b.plateOut, third.ohms(1, 1), tone.open(0), tone.ohms(0, 0));
        third.step({ -s2b.plateOut, -s3.gridOut });
        inverterVolts = tone.open(1) + tone.ohms(1, 0) * s3.followerOut;
        tone.step({ s3.followerOut });
        const double g = plates.low(inverterVolts);
        const double y = (plain ? plainLow.low(g / std::pow(1 + std::pow(std::abs(g) / 5.0, 6.0), 1 / 6.0)) * plainLevel : power.process(g) * level) * out;
        return coloured ? colour.process(y) : y;
    }

    double inverterVolts = 0;
    static constexpr double sourceOhm = 10e3, gridLeak = 1.9e6;       // the 1 M of the inverter follows the signal halfway

private:
    /** MASTER turns up the whole amplifier. Most of that is wanted as drive, not as a jump in level. */
    void makeUp(double, int) { out = dbToGain(-14.0); }

    static constexpr double level = 1.0 / 45, plainLevel = 0.28;
    double out = 1;
    bool plain = false, coloured = false;
    Net<1, 1, 1, 1> input; Net<5, 4, 2, 2> pre; Net<3, 2, 2, 2> second; Net<3, 3, 2, 2> third; Net<10, 6, 1, 2> tone;
    Stage s1a, s2a, s2b;
    Followed s3;
    PowerStage power;
    OnePole plates, plainLow;
    ValveVoice colour;
};
}
