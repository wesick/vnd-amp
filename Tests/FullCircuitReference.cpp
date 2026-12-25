/** The slow and exact way: every node of the factory drawing in one system of equations, all the
    valves at once, with nothing simplified between the stages. Compares with Source/dsp/FullCircuit.h
    Source/dsp/FullRectifier.h and Source/dsp/FullClean.h.
    clang++ -std=c++20 -O3 Tests/FullCircuitReference.cpp -o reference && ./reference */
#include "../Source/dsp/FullRectifier.h"
#include "../Source/dsp/FullClean.h"
#include <complex>
#include <cstdio>
#include <map>
#include <string>

using namespace vnd;

struct Solver
{
    struct Two { int a, b; double y, x; };
    struct Tube { int g, p, k; };
    std::map<std::string, int> names; std::vector<Two> rs, cs; std::vector<Tube> tubes; std::vector<std::pair<int, double>> supplies;
    std::vector<double> v; int input = 0; double fs;
    explicit Solver(double rate) : fs(rate) { names["0"] = 0; }
    int n(const std::string& s) { return names.emplace(s, (int) names.size()).first->second; }
    void R(const char* a, const char* b, double ohm) { rs.push_back({ n(a), n(b), 1 / ohm, 0 }); }
    void C(const char* a, const char* b, double f)   { cs.push_back({ n(a), n(b), 2 * f * fs, 0 }); }
    void T(const char* g, const char* p, const char* k)
    {
        tubes.push_back({ n(g), n(p), n(k) });
        C(g, p, 1.7e-12); C(g, k, 1.6e-12); C(g, "0", 8e-12);
    }
    void supply(const char* node, double volts) { supplies.push_back({ n(node), volts }); }

    void solve(double in, bool dc)
    {
        const int N = (int) names.size(); v.resize((size_t) N, 0.0);
        static std::vector<double> base, m; const int W = N + 1;
        base.assign((size_t) (N * W), 0);
        const auto put = [&](int a, int b, double y) { base[(size_t) (a * W + a)] += y; base[(size_t) (b * W + b)] += y; base[(size_t) (a * W + b)] -= y; base[(size_t) (b * W + a)] -= y; };
        for (auto& r : rs) put(r.a, r.b, r.y);
        for (auto& c : cs) { put(c.a, c.b, dc ? 1e-12 : c.y); if (! dc) { base[(size_t) (c.a * W + N)] += c.x; base[(size_t) (c.b * W + N)] -= c.x; } }
        for (auto& [node, volts] : supplies) { base[(size_t) (node * W + node)] += 10; base[(size_t) (node * W + N)] += 10 * volts; }
        base[(size_t) (input * W + input)] += 10; base[(size_t) (input * W + N)] += 10 * in;
        for (int it = 0; it < 200; ++it)
        {
            m = base;
            for (auto& t : tubes)
            {
                const double gk = v[(size_t) t.g] - v[(size_t) t.k], pk = v[(size_t) t.p] - v[(size_t) t.k], h = 1e-4;
                const double ip = full::plateAmps(pk, gk), gm = (full::plateAmps(pk, gk + h) - ip) / h, gp = (full::plateAmps(pk + h, gk) - ip) / h + 1e-9;
                const double ig = full::gridAmps(gk), gg = (full::gridAmps(gk + h) - ig) / h;
                const double restP = ip - gm * gk - gp * pk, restG = ig - gg * gk;
                const auto add = [&](int row, int col, double y) { m[(size_t) (row * W + col)] += y; };
                add(t.p, t.g, gm); add(t.p, t.p, gp); add(t.p, t.k, -gm - gp); add(t.p, N, -restP);
                add(t.k, t.g, -gm - gg); add(t.k, t.p, -gp); add(t.k, t.k, gm + gp + gg); add(t.k, N, restP + restG);
                add(t.g, t.g, gg); add(t.g, t.k, -gg); add(t.g, N, -restG);
            }
            for (int i = 1; i < N; ++i)
            {
                int best = i; for (int k = i + 1; k < N; ++k) if (std::abs(m[(size_t) (k * W + i)]) > std::abs(m[(size_t) (best * W + i)])) best = k;
                if (best != i) for (int j = i; j < W; ++j) std::swap(m[(size_t) (i * W + j)], m[(size_t) (best * W + j)]);
                for (int k = i + 1; k < N; ++k)
                {
                    const double f = m[(size_t) (k * W + i)] / m[(size_t) (i * W + i)];
                    if (f != 0) for (int j = i; j < W; ++j) m[(size_t) (k * W + j)] -= f * m[(size_t) (i * W + j)];
                }
            }
            double worst = 0;
            for (int i = N - 1; i > 0; --i)
            {
                double x = m[(size_t) (i * W + N)];
                for (int j = i + 1; j < N; ++j) x -= m[(size_t) (i * W + j)] * m[(size_t) (j * W + N)];
                m[(size_t) (i * W + N)] = x / m[(size_t) (i * W + i)];
            }
            for (int i = 1; i < N; ++i)
            {
                const double move = m[(size_t) (i * W + N)] - v[(size_t) i];
                worst = std::max(worst, std::abs(move)); v[(size_t) i] += std::clamp(move, dc ? -20.0 : -5.0, dc ? 20.0 : 5.0);
            }
            if (worst < 1e-6) break;
        }
        for (auto& c : cs) { const double u = v[(size_t) c.a] - v[(size_t) c.b]; c.x = dc ? c.y * u : 2 * c.y * u - c.x; }
    }
};

static void build(Solver& s, bool lead, const double* knob)
{
    constexpr double k = 1e3, M = 1e6, u = 1e-6, n = 1e-9, p = 1e-12;
    s.input = s.n("jack"); s.supply("V1", 280); s.supply("V2", 300);
    s.R("jack", "a", 22*k); s.C("a", "0", 39*p); s.C("a", "b", 100*n); s.R("b", "0", 1*M); s.R("b", "g1", 68*k);
    s.T("g1", "p1", "k1"); s.R("V1", "p1", 220*k); s.R("k1", "0", 1820); s.C("k1", "0", 1*u);
    const double turn = full::audioPot(knob[0], 0.05), top = 1*M * (1 - turn) + 50, bottom = 1*M * turn + 50;
    s.C("p1", "q", 22*n);
    if (lead) { s.R("q", "n", 470*k); s.C("q", "n", 2.2*n); s.R("n", "0", 1*M); s.R("n", "w", 1*M); s.C("n", "w", 1*n); }
    else      { s.R("q", "z", 2.2*M); s.C("q", "z", 470*p); s.R("z", "n", 1*M); s.C("z", "n", 470*p); s.C("n", "w", 180*p); }
    s.R("n", "w", top); s.R("w", "0", bottom); s.R("w", "g2", 470*k);
    s.T("g2", "p2", "k2"); s.R("V1", "p2", 100*k); s.R("k2", "0", 1820); s.C("k2", "0", lead ? 1*u : 23*u);
    s.C("p2", "c", 22*n); s.R("c", "g3", 470*k); s.R("g3", "0", lead ? 1*M : 1*M * 220*k / (1*M + 220*k));
    s.T("g3", "p3", "k3"); s.R("V1", "p3", 100*k); s.R("k3", "0", 39*k);
    s.C("p3", "d", 22*n); s.C("d", "0", 1*n); s.R("d", "0", 330*k); s.R("d", "g4", 220*k);
    s.T("g4", "p4", "k4"); s.R("V2", "p4", 220*k); s.R("k4", "0", 1820); s.C("k4", "0", 1*u);
    s.R("p4", "e", 1*M); s.C("e", "g5", 22*n); s.R("g5", "0", 100*k);
    s.T("g5", "p5", "k5"); s.R("V2", "p5", 220*k); s.R("k5", "0", 2200);
    s.R("p5", "f", 1*M); s.C("f", "g6", 22*n); s.R("g6", "0", 1*M); s.R("g6", "o", 1*M);
    s.T("g6", "p6", "k6"); s.R("V2", "p6", 100*k); s.R("k6", "0", 2200); s.C("p6", "o", 22*n);
    const double t = knob[3] / 10, m = knob[2] / 10, b = full::audioPot(knob[1], 0.05), vol = full::audioPot(knob[6], 0.10);
    s.R("o", "t", 470*k); s.R("t", "0", 33*k); s.C("t", "t2", 10*n); s.R("t2", "0", 47*k); s.C("t", "h", 570*p); s.R("t", "sl", 47*k);
    s.R("h", "hw", 250*k * (1 - t) + 50); s.R("hw", "l", 250*k * t + 50); s.C("sl", "l", 22*n); s.R("l", "mt", 1*M * b + 50);
    s.R("mt", "0", 47*k); s.R("mt", "mw", 50*k * (1 - m) + 50); s.R("mw", "0", 50*k * m + 50); s.C("sl", "mw", 22*n);
    s.R("hw", "0", 1*M); s.R("hw", "post", 1*M * (1 - vol) + 50); s.R("post", "0", 1*M * vol + 1);
    // Bootstrapped follower, effects loop, driver
    s.C("post", "g7", 22*n); s.R("g7", "0", 2.2*M); s.R("g7", "k7b", 1*M); s.T("g7", "V2", "k7"); s.R("k7", "k7b", 1*k); s.R("k7b", "0", 100*k);
    s.C("k7", "s1", 330*n); s.R("s1", "0", 100*k); s.C("s1", "s2", 330*n); s.R("s2", "0", 100*k * 220 / 320); s.C("s2", "g8", 47*n); s.R("g8", "0", 1*M);
    s.T("g8", "p8", "k8"); s.R("V2", "p8", 68*k); s.R("k8", "0", 3300); s.C("k8", "0", 4.7*n);
    s.C("p8", "pi", 22*n); s.R("pi", "0", 580*k);
}

static void buildRectifier(Solver& s, const double* knob)
{
    constexpr double k = 1e3, M = 1e6, u = 1e-6, n = 1e-9, p = 1e-12;
    s.input = s.n("jack"); s.supply("E", 402); s.supply("D", 406); s.supply("Cc", 422);
    s.R("jack", "g1", full::Rectifier::sourceOhm); s.R("g1", "0", 1*M);
    s.T("g1", "p1", "k1"); s.R("E", "p1", 220*k); s.R("k1", "0", 1800); s.C("k1", "0", 1*u);
    s.C("p1", "q", 20*n); s.R("q", "0", 2.2*M); s.R("q", "n", 680*k); s.C("q", "n", 2*n); s.R("q", "n", 2.2*M); s.C("q", "n", 82*p);
    const double turn = full::audioPot(knob[0], 0.10), t = knob[3] / 10, m = knob[2] / 10, b = full::audioPot(knob[1], 0.10), vol = full::audioPot(knob[6], 0.10);
    s.R("n", "w", 1*M * (1 - turn) + 50); s.R("w", "0", 1*M * turn + 50); s.C("n", "w", 1*n);
    s.R("w", "g2", 470*k); s.C("g2", "0", 20*p);
    s.T("g2", "p2", "k2"); s.R("D", "p2", 100*k); s.R("k2", "0", 1800); s.C("k2", "0", 1*u);
    s.C("p2", "c", 20*n); s.R("c", "g3", 470*k); s.R("g3", "0", 1*M);
    s.T("g3", "p3", "k3"); s.R("D", "p3", 100*k); s.C("D", "p3", 1*n); s.R("k3", "0", 39*k);
    s.C("p3", "d", 20*n); s.R("d", "0", 330*k); s.R("d", "g4", 220*k);
    s.T("g4", "p4", "k4"); s.R("Cc", "p4", 220*k); s.R("k4", "0", 1800); s.C("k4", "0", 1*u);
    s.T("p4", "Cc", "k5"); s.R("k5", "0", 100*k); s.R("k5", "0", 1.05*M);
    s.C("k5", "h", 680*p); s.R("k5", "sl", 47*k); s.R("h", "hw", 250*k * (1 - t) + 50); s.R("hw", "l", 250*k * t + 50);
    s.C("sl", "l", 20*n); s.R("l", "mt", 1*M * b + 50); s.R("mt", "mw", 25*k * (1 - m) + 50); s.R("mw", "0", 25*k * m + 50); s.C("sl", "mw", 20*n);
    s.R("hw", "x", 22*k + 2.5*k * knob[4]); s.C("x", "0", 3*n);
    s.R("hw", "post", 1*M * (1 - vol) + 50); s.R("post", "0", 1*M * vol + 1);
    s.C("post", "pi", 20*n); s.R("pi", "0", full::Rectifier::gridLeak); s.C("pi", "0", 58*p);
}

/** The clean one: both valves on the shared cathodes, springs at rest. Knobs: gain, bass, low mid, treble, bright, -, master. */
static void buildClean(Solver& s, const double* knob)
{
    constexpr double k = 1e3, M = 1e6, u = 1e-6, n = 1e-9, p = 1e-12;
    s.input = s.n("jack"); s.supply("D", 410);
    s.R("jack", "g1", full::Clean::sourceOhm); s.R("g1", "0", 1*M);
    s.T("g1", "p1", "k1"); s.R("D", "p1", 100*k); s.R("k1", "0", 1500); s.C("k1", "0", 25*u);
    const double t = full::audioPot(knob[3], 0.10), b = full::audioPot(knob[1], 0.10), m = full::audioPot(knob[2], 0.10), vol = full::audioPot(knob[0], 0.10), loud = full::audioPot(knob[6], 0.10);
    s.C("p1", "h", 250*p); s.R("p1", "sl", 100*k); s.C("sl", "l", 100*n); s.C("sl", "mt", 47*n);
    s.R("h", "w", 250*k * (1 - t) + 50); s.R("w", "l", 250*k * t + 50); s.R("l", "mt", 250*k * b + 50); s.R("mt", "0", 10*k * m + 20);
    s.R("w", "g2", 1*M * (1 - vol) + 50); s.R("g2", "0", 1*M * vol + 10); if (knob[4] > 5) s.C("w", "g2", 120*p);
    s.T("g2", "p2", "k2"); s.R("D", "p2", 100*k); s.R("k2", "0", 820); s.C("k2", "0", 25*u);
    s.R("gx", "0", 1*M); s.T("gx", "px", "k2"); s.R("D", "px", 100*k);              // the other channel
    s.C("p2", "n", 20*n); s.R("n", "g3", 3.3*M); s.C("n", "g3", 10*p); s.R("g3", "0", 220*k); s.R("g3", "0", 470*k); s.C("n", "rd", 500*p); s.R("rd", "0", 1*M);
    s.T("g3", "p3", "k3"); s.R("D", "p3", 100*k); s.R("k3", "0", 820); s.C("k3", "0", 25*u);
    s.R("gr", "0", 220*k); s.T("gr", "pr", "k3"); s.R("D", "pr", 100*k);            // the one that recovers the springs
    s.C("p3", "q", 100*n); s.R("q", "0", 50*k); s.R("q", "bus", 220*k); s.R("bus", "0", 258*k);
    s.R("bus", "mv", 1*M * (1 - loud) + 50); s.R("mv", "0", 1*M * loud + 10); s.C("mv", "pi", 1*n); s.R("pi", "0", full::Clean::gridLeak); s.C("pi", "0", 40*p);
}

int main(int argc, char** argv)
{
    const int only = argc > 1 ? std::atoi(argv[1]) : -1;      // 0..15: one setting each, to run side by side; from 8 the rectifier head, from 12 the clean one
    int number = 0;
    constexpr double fs = 384000;
    const double knobSets[][8] { { 5, 5, 5, 5, 5, 5, 4 }, { 3, 5, 5, 5, 5, 5, 3 }, { 8, 6, 3, 7, 5, 5, 5 }, { 5, 5, 5, 5, 5, 5, 8 } };
    double worstWave = -200;
    for (int which : { 1, 0, 2, 3 }) for (auto& knob : knobSets) {
        const bool lead = which == 1, rectifier = which == 2, clean = which == 3;
        if (only >= 0 && number++ != only) continue; for (double amp : { 0.02, 0.2, 0.8 })
    {
        Solver s(fs); if (clean) buildClean(s, knob); else if (rectifier) buildRectifier(s, knob); else build(s, lead, knob); s.n("0"); s.solve(0, true);
        full::Amp a; a.reset(); a.set(fs, lead, V6L6, knob[0], knob[1], knob[2], knob[3], knob[4], knob[5], knob[6]);
        full::Rectifier o; o.reset(); o.set(fs, V6L6, knob[0], knob[1], knob[2], knob[3], knob[4], knob[6]);
        full::Clean f; f.reset(); f.set(fs, V6L6, knob[0], knob[4] > 5, knob[1], knob[2], 5, knob[3], 0, knob[6]);
        if (clean && amp == 0.02 && &knob == &knobSets[0])
        {
            printf("clean, in the drawing 250 240 280 V:"); for (const char* q : { "p1", "p2", "p3" }) printf(" %.0f", s.v[(size_t) s.n(q)]); puts(" V");
        }
        if (rectifier && amp == 0.02 && &knob == &knobSets[0])
        {
            printf("rectifier, in the drawing 200 280 384 213 216 V:"); for (const char* q : { "p1", "p2", "p3", "p4", "k5" }) printf(" %.0f", s.v[(size_t) s.n(q)]); puts(" V");
        }
        if (lead && amp == 0.02 && &knob == &knobSets[0])
        {
            printf("plates:"); for (const char* q : { "p1", "p2", "p3", "p4", "p5", "p6", "p8" }) printf(" %.0f", s.v[(size_t) s.n(q)]); puts(" V");
        }
        // A plucked low E with its overtones, 60 ms
        const int n = (int) (0.060 * fs); std::vector<double> x((size_t) n), y((size_t) n);
        for (int i = 0; i < n; ++i)
        {
            const double t = i / fs; double in = 0;
            for (int h = 1; h < 9; ++h) in += std::sin(2 * pi * 82.41 * h * t) / h * std::exp(-t * h * 6);
            in *= amp * (1 - std::exp(-t * 2000));
            s.solve(in, false); x[(size_t) i] = s.v[(size_t) s.n("pi")]; if (clean) f.process(in); else if (rectifier) o.process(in); else a.process(in);
            y[(size_t) i] = clean ? f.inverterVolts : rectifier ? o.inverterVolts : a.inverterVolts;
        }
        // Best lag of a few samples (the averaging delays half a sample per stage), then the difference
        double best = 1e9, power = 0, gain = 1; int lag = 0;
        for (int d = 0; d < 6; ++d)
        {
            double e = 0, xx = 0, xy = 0, yy = 0;
            for (int i = 0; i < n - 9; ++i) { const double p = x[(size_t) i], q = y[(size_t) (i + d)]; xx += p * p; xy += p * q; yy += q * q; }
            e = yy - xy * xy / xx; if (e / yy < best) { best = e / yy; lag = d; gain = xy / xx; power = std::sqrt(xx / n); }
        }
        const double db = 10 * std::log10(best); worstWave = std::max(worstWave, db);
        printf("%s pre %.0f post %.0f in %.2f V: exact %6.2f V, level error %+.2f dB, waveform difference %.1f dB (lag %d)\n", clean ? "clean " : rectifier ? "rectif" : lead ? "lead  " : "rhythm", knob[0], knob[6], amp, power, gainToDb(gain), db, lag);
    } }
    if (only < 0) printf("largest waveform difference %.1f dB\n", worstWave);
}
