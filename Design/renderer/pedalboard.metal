#include <metal_stdlib>
using namespace metal;
struct Params { uint width, height, sample, on; };
enum { NONE, BOARD, BODY, FACE, KNOB, KNOBTOP, SKIRT, CHROME, LAMP, STRIP, DOT, CABLE, BEZEL, GLASSD, NUT, PLUNGER };
struct Hit { float d; int m; };
struct Rng { uint s; };
static float rnd(thread Rng& r) { r.s = r.s * 747796405u + 2891336453u; uint w = ((r.s >> ((r.s >> 28u) + 4u)) ^ r.s) * 277803737u; return float((w >> 22u) ^ w) * 2.3283064e-10f; }
static float hash1(float2 p) { p = fract(p * float2(123.34, 456.21)); p += dot(p, p + 45.32); return fract(p.x * p.y); }
static float noise2(float2 p) { float2 i = floor(p), f = fract(p); f = f * f * (3 - 2 * f); return mix(mix(hash1(i), hash1(i + float2(1, 0)), f.x), mix(hash1(i + float2(0, 1)), hash1(i + 1), f.x), f.y); }
static float fbm(float2 p) { float a = .5, s = 0; for (int i = 0; i < 5; ++i) { s += a * noise2(p); p = p * 2.03 + 17.1; a *= .5; } return s; }
static void add(thread Hit& h, float d, int m) { if (d < h.d) { h.d = d; h.m = m; } }
static float box(float3 p, float3 b, float r) { float3 q = abs(p) - b + r; return length(max(q, 0.0f)) + min(max(q.x, max(q.y, q.z)), 0.0f) - r; }
static float rbox2(float2 p, float2 b, float r) { float2 q = abs(p) - b + r; return length(max(q, 0.0f)) + min(max(q.x, q.y), 0.0f) - r; }
/** A box with a large corner radius seen from above and a small one on its edges, like a die-cast enclosure. */
static float cast3(float3 p, float3 b, float corner, float edge) { float2 e = float2(rbox2(p.xy, b.xy, corner), abs(p.z) - b.z) + edge; return min(max(e.x, e.y), 0.0f) + length(max(e, 0.0f)) - edge; }
static float cylZ(float3 p, float r, float h, float e) { float2 d = float2(length(p.xy) - r, abs(p.z) - h) + e; return min(max(d.x, d.y), 0.0f) + length(max(d, 0.0f)) - e; }
static float cylX(float3 p, float r, float h, float e) { return cylZ(p.yzx, r, h, e); }
static float hexZ(float3 p, float r, float h) { float2 q = abs(p.xy); float d = max(q.x * .866 + q.y * .5, q.y) - r; return max(d, abs(p.z) - h); }
static float hexX(float3 p, float r, float h) { return hexZ(p.yzx, r, h); }
static float seg(float3 p, float3 a, float3 b) { float3 pa = p - a, ba = b - a; return length(pa - ba * clamp(dot(pa, ba) / dot(ba, ba), 0.0f, 1.0f)); }

constant float2 OD { -4.22, -.18 }, ODH { 1.32, 2.00 };
constant float2 DL { -.66, -.10 }, DLH { 1.56, 2.14 };
constant float2 RM { 3.60, -.02 }, RMH { 1.98, 2.24 };
constant float ODT = .80, DLT = .86, RMT = .92;          // height of the faces above the board
constant float3 RED { 1.0, .045, .018 }, GREEN { .05, 1.0, .28 }, CYAN { .03, .55, 1.0 };
static int pedalAt(float x) { return x < -2.53 ? 0 : x < 1.26 ? 1 : 2; }
static float2 middle(int k) { return k == 0 ? OD : k == 1 ? DL : RM; }
static float2 halfOf(int k) { return k == 0 ? ODH : k == 1 ? DLH : RMH; }
static float topOf(int k) { return k == 0 ? ODT : k == 1 ? DLT : RMT; }
static float3 colourOf(int k) { return k == 0 ? RED : k == 1 ? GREEN : CYAN; }

static void knob(thread Hit& h, float3 q, float R, float H)
{
    float far = length(q.xy) - R * 1.5;
    if (far > .2) { add(h, far, NONE); return; }
    float a = atan2(q.y, q.x), r = length(q.xy);
    add(h, cylZ(q - float3(0, 0, .035), R * 1.16, .035, .014), SKIRT);
    float teeth = .020 * R / .4 * smoothstep(-.35, .55, cos(a * floor(R * 90)));
    add(h, cylZ(q - float3(0, 0, H * .5), R - teeth, H * .5, .035) * .7, KNOB);
    add(h, cylZ(q - float3(0, 0, H), R * .80, .030, .022), KNOBTOP);
    (void) r;
}
static void screwAt(thread Hit& h, float3 s, float turnBy)
{
    float2 t = float2(s.x * cos(turnBy) + s.y * sin(turnBy), s.y * cos(turnBy) - s.x * sin(turnBy));
    float head = max(length(s * float3(1, 1, 1.8)) - .095, -s.z);
    add(h, max(head, -max(min(max(abs(t.x) - .016, abs(t.y) - .058), max(abs(t.y) - .016, abs(t.x) - .058)), .018 - s.z)) * .8, CHROME);
    add(h, cylZ(s, .125, .012, .006), CHROME);
}
static void footswitch(thread Hit& h, float3 s, float k)
{
    float a = atan2(s.y, s.x);
    add(h, cylZ(s - float3(0, 0, .016), (.385 + .012 * smoothstep(-.4, .4, cos(a * 22))) * k, .016, .006) * .8, NUT);
    float3 q = float3(s.x * .94 - s.y * .34, s.x * .34 + s.y * .94, s.z);
    add(h, max(hexZ(q - float3(0, 0, .095), .292 * k, .065), length(q.xy) - .325 * k + (q.z - .10) * .35) - .006, NUT);
    float grooves = .008 * sin(s.z * 150);
    add(h, max(cylZ(s - float3(0, 0, .215), (.205 * k) + grooves, .065, .01), -(length(s.xy) - .150 * k)) * .7, CHROME);
    add(h, cylZ(s - float3(0, 0, .36), .128 * k, .17, .012), PLUNGER);
    float3 d = s - float3(0, 0, .52);
    add(h, max(length(d * float3(1, 1, 1.7)) - .168 * k, -d.z - .03) * .6, PLUNGER);
}
static void jackAt(thread Hit& h, float3 q, float side)     // q: from the wall of the box, x outwards
{
    q.x *= side;
    add(h, hexX(q - float3(.05, 0, 0), .24, .05) - .008, CHROME);
    add(h, cylX(q - float3(.15, 0, 0), .165, .07, .02), CHROME);
    add(h, cylX(q - float3(.36, 0, 0), .185, .16, .06), CHROME);        // plug
    add(h, cylX(q - float3(.58, 0, 0), .145, .09, .04), CABLE);
}
static Hit map(float3 p)
{
    Hit h { 1e9, NONE };
    add(h, p.z, BOARD);
    // ---- overdrive
    {
        float3 q = p - float3(OD, 0);
        float b = box(q - float3(0, 0, .45), float3(ODH + .9, 1.3), 0);
        if (b > .15) add(h, b, NONE);
        else
        {
            add(h, cast3(q - float3(0, 0, ODT * .5 + .06), float3(ODH, ODT * .5 - .06), .24, .15), BODY);
            add(h, cast3(q - float3(0, 0, ODT - .006), float3(ODH - .14, .012), .14, .008), FACE);
            add(h, box(float3(abs(q.x) - ODH.x + .30, abs(q.y) - ODH.y + .30, q.z - .05), float3(.14, .14, .05), .05), CABLE);
            float3 f = q - float3(0, 0, ODT);
            screwAt(h, float3(abs(f.x) - ODH.x + .30, abs(f.y) - ODH.y + .30, f.z), q.x * 3 + q.y * 2);
            knob(h, float3(abs(f.x) - .62, f.y - 1.22, f.z), .36, .42);
            knob(h, f - float3(0, .40, 0), .29, .38);
            // light slot
            float3 s = f - float3(0, -.20, 0);
            add(h, max(box(s, float3(.92, .085, .045), .04), -box(s, float3(.85, .034, .2), .02)), BEZEL);
            add(h, box(s - float3(0, 0, .006), float3(.85, .034, .016), .012), STRIP);
            // lamp
            float3 l = f - float3(0, -.98, 0);
            add(h, max(cylZ(l - float3(0, 0, .03), .155, .035, .012), -(length(l.xy) - .105)), CHROME);
            add(h, length(l * float3(1, 1, 1.25)) - .11, LAMP);
            footswitch(h, f - float3(0, -1.47, 0), .92);
            jackAt(h, q - float3(ODH.x, .05, .42), 1);
            jackAt(h, q - float3(-ODH.x, .05, .42), -1);
        }
    }
    // ---- delay
    {
        float3 q = p - float3(DL, 0);
        float b = box(q - float3(0, 0, .5), float3(DLH + .9, 1.3), 0);
        if (b > .15) add(h, b, NONE);
        else
        {
            add(h, cast3(q - float3(0, 0, DLT * .5 + .06), float3(DLH, DLT * .5 - .06), .26, .16), BODY);
            add(h, cast3(q - float3(0, 0, DLT - .006), float3(DLH - .14, .012), .15, .008), FACE);
            add(h, box(float3(abs(q.x) - DLH.x + .32, abs(q.y) - DLH.y + .32, q.z - .05), float3(.15, .15, .05), .05), CABLE);
            float3 f = q - float3(0, 0, DLT);
            screwAt(h, float3(abs(f.x) - DLH.x + .30, abs(f.y) - DLH.y + .30, f.z), q.x * 2 + q.y * 4);
            knob(h, float3(abs(f.x) - .78, f.y - 1.36, f.z), .40, .44);
            knob(h, f - float3(0, .58, 0), .32, .40);
            float3 s = f - float3(0, -.30, 0);
            add(h, max(box(s, float3(1.10, .072, .045), .035), -box(s, float3(1.03, .024, .2), .015)), BEZEL);
            add(h, box(s - float3(0, 0, .004), float3(1.03, .024, .014), .008), STRIP);
            float3 l = f - float3(.98, -1.45, 0);
            add(h, max(cylZ(l - float3(0, 0, .03), .150, .035, .012), -(length(l.xy) - .100)), CHROME);
            add(h, length(l * float3(1, 1, 1.25)) - .105, LAMP);
            footswitch(h, f - float3(0, -1.55, 0), 1.0);
            jackAt(h, q - float3(DLH.x, .02, .44), 1);
            jackAt(h, q - float3(-DLH.x, .02, .44), -1);
        }
    }
    // ---- room
    {
        float3 q = p - float3(RM, 0);
        float b = box(q - float3(0, 0, .5), float3(RMH + .9, 1.3), 0);
        if (b > .15) add(h, b, NONE);
        else
        {
            add(h, cast3(q - float3(0, 0, RMT * .5 + .06), float3(RMH, RMT * .5 - .06), .28, .17), BODY);
            add(h, cast3(q - float3(0, 0, RMT - .006), float3(RMH - .15, .012), .16, .008), FACE);
            add(h, box(float3(abs(q.x) - RMH.x + .34, abs(q.y) - RMH.y + .34, q.z - .05), float3(.16, .16, .05), .05), CABLE);
            float3 f = q - float3(0, 0, RMT);
            screwAt(h, float3(abs(f.x) - RMH.x + .32, abs(f.y) - RMH.y + .32, f.z), q.x * 2 - q.y * 3);
            knob(h, float3(abs(f.x) - .92, f.y - 1.36, f.z), .52, .48);
            float3 w = f - float3(0, .10, 0);
            add(h, max(box(w, float3(1.46, .46, .06), .06), -box(w, float3(1.36, .37, .2), .04)), BEZEL);
            add(h, box(w, float3(1.37, .38, .014), .006), GLASSD);
            float3 s = f - float3(0, -.52, 0);
            add(h, max(box(s, float3(1.45, .072, .045), .035), -box(s, float3(1.38, .024, .2), .015)), BEZEL);
            add(h, box(s - float3(0, 0, .004), float3(1.38, .024, .014), .008), STRIP);
            float3 l = f - float3(1.30, -1.55, 0);
            add(h, max(cylZ(l - float3(0, 0, .03), .160, .038, .012), -(length(l.xy) - .106)), CHROME);
            add(h, length(l * float3(1, 1, 1.25)) - .112, LAMP);
            footswitch(h, f - float3(0, -1.66, 0), 1.08);
            jackAt(h, q - float3(RMH.x, .05, .46), 1);
            jackAt(h, q - float3(-RMH.x, .05, .46), -1);
        }
    }
    // short patch cables between the boxes and the two leads leaving the picture
    if (p.z < 1.1)
    {
        float d = 1e9;
        d = min(d, seg(p, float3(OD.x + ODH.x + .30, -.16, .42), float3(DL.x - DLH.x - .30, -.08, .44)));
        d = min(d, seg(p, float3(DL.x + DLH.x + .30, -.08, .44), float3(RM.x - RMH.x - .30, .03, .46)));
        float l0 = OD.x - ODH.x - .62, r0 = RM.x + RMH.x + .62;
        d = min(d, seg(p, float3(l0, -.13, .42), float3(l0 - .5, -.55, .12)));
        d = min(d, seg(p, float3(l0 - .5, -.55, .12), float3(-8.2, -1.6, .12)));
        d = min(d, seg(p, float3(r0, .03, .46), float3(r0 + .5, -.5, .12)));
        d = min(d, seg(p, float3(r0 + .5, -.5, .12), float3(8.2, -1.8, .12)));
        add(h, (d - .105) * .9, CABLE);
    }
    return h;
}
static float3 normalAt(float3 p) { const float e = .0012; const float2 k = float2(1, -1);
    return normalize(k.xyy * map(p + k.xyy * e).d + k.yyx * map(p + k.yyx * e).d + k.yxy * map(p + k.yxy * e).d + k.xxx * map(p + k.xxx * e).d); }
static bool march(float3 o, float3 d, float far, thread float& t, thread int& m)
{
    t = .002;
    for (int i = 0; i < 220; ++i) { Hit h = map(o + d * t); if (h.m != NONE && h.d < .0005 + t * .00002) { m = h.m; return true; } t += max(h.d * .9f, .0007f); if (t > far) return false; }
    m = map(o + d * t).m; return m != NONE;
}
struct Area { float3 c, u, v, e; };
static Area softbox(int i)
{
    if (i == 0) return { float3(-9, 8, 9), float3(3.2, 0, 3.2), float3(-1.6, 3.2, 1.6), float3(.95, .96, 1.0) * 6.5 };
    if (i == 1) return { float3(8.5, 6.5, 5), float3(1.0, 0, -1.7), float3(0, 3.6, -.6), float3(.62, .74, 1.0) * 5.0 };
    return { float3(0, 10.5, 3.0), float3(7, 0, 0), float3(0, .35, .9), float3(1, .9, .8) * 7.0 };
}
// what polished metal sees above and behind the camera: a studio with soft walls
static float3 studio(float3 d)
{
    float a = smoothstep(.55, .95, dot(d, normalize(float3(-.45, .65, .62))));
    float b = smoothstep(.80, .97, dot(d, normalize(float3(.62, .28, .73))));
    float low = smoothstep(.2, -.6, d.y) * smoothstep(0.0, .5, d.z);
    float stripe = smoothstep(.02, .10, abs(d.x + .18)) * (.75 + .25 * smoothstep(.0, .5, d.y));
    return float3(.015, .016, .02) + a * stripe * float3(.85, .82, .78) + b * float3(.50, .62, .90) + low * float3(.14, .12, .11);
}
static float3 seen(float3 o, float3 d, float tmax)
{
    float3 e = 0;
    for (int i = 0; i < 3; ++i) { Area L = softbox(i); float3 n = normalize(cross(L.u, L.v)); float t = dot(L.c - o, n) / dot(d, n); if (t <= 0 || t > tmax) continue;
        float3 q = o + d * t - L.c; float a = dot(q, L.u) / dot(L.u, L.u), b = dot(q, L.v) / dot(L.v, L.v); e += L.e * smoothstep(1.0, .6, abs(a)) * smoothstep(1.0, .6, abs(b)); }
    return e;
}
static float3 emission(int m, float3 p) { float3 c = colourOf(pedalAt(p.x)); if (m == LAMP) return c * 3.4 + .06; if (m == STRIP) return c * 1.35 + .02; return 0; }
struct Mat { float3 base, spec; float ax, ay; bool metal; };

kernel void render(texture2d<float, access::read_write> acc [[texture(0)]], texture2d<float> print [[texture(1)]], constant Params& P [[buffer(0)]], uint2 id [[thread_position_in_grid]])
{
    Rng r { id.x + id.y * P.width }; rnd(r); r.s ^= P.sample * 2654435769u; rnd(r); r.s += P.sample; rnd(r);
    constexpr sampler smp(filter::linear, address::clamp_to_zero);
    float2 px = (float2(id) + float2(rnd(r), rnd(r))) / float2(P.width, P.height) * 2 - 1;
    float aspect = float(P.width) / float(P.height);
    // The camera sits a little towards the player: one sees the front walls of the boxes
    const float3 look = float3(0, 0, .8), eye = look + float3(0, -sin(.36), cos(.36)) * 26;
    float3 fw = normalize(look - eye), rt = normalize(cross(fw, float3(0, 1, 0))), up = cross(rt, fw);
    float halfW = 6.7 / 26.0;
    float3 d = normalize(fw + rt * px.x * halfW - up * px.y * halfW / aspect), o = eye;
    { float a = rnd(r) * 6.2831853, q = sqrt(rnd(r)) * .09; float3 f = o + d * (25.5 / dot(d, fw)); o += (rt * cos(a) + up * sin(a)) * q; d = normalize(f - o); }

    float3 light = 0, through = 1; bool camera = true, sampled = false, mirrorish = false;
    for (int bounce = 0; bounce < 6; ++bounce)
    {
        float t; int m = NONE; bool hit = march(o, d, 70, t, m);
        if (! camera && ! sampled) light += through * min(seen(o, d, hit ? t : 1e6), 20.0f);
        if (! hit) { light += through * (camera ? float3(.0025) : studio(d) * (mirrorish ? 1.0 : .12)); break; }
        float3 p = o + d * t, n = normalAt(p); if (dot(n, d) > 0) n = -n;
        const bool lit = (P.on >> pedalAt(p.x)) & 1;
        if ((m == LAMP || m == STRIP) && lit) { if (camera || ! sampled) light += through * emission(m, p) * (m == LAMP ? (.35 + .65 * pow(max(0.0f, -dot(n, d)), 3.0f)) : 1.0f); break; }

        Mat M { float3(.02), float3(.04), .3, .3, false };
        int k = pedalAt(p.x);
        float2 local = p.xy - middle(k), half_ = halfOf(k);
        float2 uv = abs(n.z) > .6 ? p.xy : abs(n.y) > .6 ? p.xz : p.zy;
        float scratch = smoothstep(.83, .90, noise2(float2(uv.x * 2.2 + uv.y * 1.3, (uv.y - uv.x * .45) * 140))) * smoothstep(.55, .75, fbm(uv * 1.7 + 3));
        float smudge = fbm(uv * 2.3 + 11);
        if (m == BOARD)
        {   // dark slate-like board, satin, so that the lamps mirror softly in it
            float g = fbm(p.xy * 1.4), fine = noise2(p.xy * 55);
            M.base = float3(.0075, .0078, .0088) * (.6 + .9 * g) + .002 * fine; M.spec = .045; M.ax = M.ay = .09 + .17 * fbm(p.xy * .9 + 7) + .05 * fine;
            n = normalize(n + float3(noise2(p.xy * 38) - .5, noise2(p.xy * 38 + 5) - .5, 0) * .025);
        }
        else if (m == BODY)
        {   // textured powder coat, worn to bare metal on the edges
            float h0 = noise2(uv * 48), hx = noise2(uv * 48 + float2(.3, 0)), hy = noise2(uv * 48 + float2(0, .3));
            float3 X = normalize(abs(n.y) < .9 ? cross(float3(0, 1, 0), n) : cross(float3(0, 0, 1), n)), Y = cross(n, X);
            n = normalize(n - (X * (hx - h0) + Y * (hy - h0)) * .22);
            float top = topOf(k);
            float edge = smoothstep(-.16, -.02, rbox2(local, half_, .26)) * smoothstep(top - .22, top - .07, p.z);
            float chip = smoothstep(.56, .68, fbm(uv * 7 + 3) * .7 + .3 * noise2(uv * 40)) * edge;
            M.base = (k == 0 ? float3(.0115, .0105, .0105) : k == 1 ? float3(.0105, .0135, .0120) : float3(.016, .019, .024)) * (.8 + .5 * smudge); M.spec = .05; M.ax = M.ay = .24 + .14 * smudge;
            if (chip > rnd(r) * .9 + .05) { M.metal = true; M.spec = float3(.40, .39, .38); M.ax = M.ay = .22; }
        }
        else if (m == FACE)
        {   // brushed and blackened aluminium
            float fine = fbm(float2(p.x * 1.3, p.y * 230)) - .5, cloud = fbm(p.xy * float2(.8, 2.0) + 3) - .5;
            M.metal = true; M.spec = (k == 0 ? float3(.050, .047, .047) : k == 1 ? float3(.044, .056, .050) : float3(.052, .060, .074)) * (1 + .9 * fine + .35 * cloud);
            M.ax = .12 + .07 * smudge; M.ay = .34 + .08 * cloud; n = normalize(n + float3(0, fine * .07, 0));
            if (scratch > .55 && smudge > .5) { M.spec *= 2.4; M.ax = M.ay = .2; }
            float ink = print.sample(smp, float2((p.x + 6.7) / 13.4, (3.443056 - p.y) / 6.886111)).r;
            if (rnd(r) < ink * (.93 - .5 * smoothstep(.68, .8, fbm(p.xy * 9)))) { M.metal = false; M.base = float3(.80, .79, .76); M.spec = .03; M.ax = M.ay = .45; }
        }
        else if (m == KNOB) { M.metal = true; M.spec = float3(.46, .46, .47) * (.9 + .2 * smudge); M.ax = M.ay = .17 + .08 * smudge; }
        else if (m == SKIRT) { M.metal = true; M.spec = float3(.055, .055, .06); M.ax = M.ay = .22; }
        else if (m == KNOBTOP)
        {   // spun aluminium: fine circles
            float2 c = k == 0 ? (local.y > .85 ? float2(abs(local.x) - .62, local.y - 1.22) : local - float2(0, .40)) : k == 1 ? (local.y > 1.0 ? float2(abs(local.x) - .78, local.y - 1.36) : local - float2(0, .58)) : float2(abs(local.x) - .92, local.y - 1.36);
            float rr = length(c); float2 dir = normalize(c + 1e-5);
            float ring = fbm(float2(rr * 260, 1.3)) - .5;
            M.metal = true; M.spec = float3(.40, .40, .42) * (1 + .45 * ring); M.ax = M.ay = .30 + .14 * abs(ring);
            n = normalize(n + float3(dir * ring * .34, 0));
        }
        else if (m == CHROME) { M.metal = true; M.spec = float3(.46, .45, .44) * (.65 + .6 * smudge); M.ax = M.ay = .09 + .16 * smoothstep(.45, .7, smudge); }
        else if (m == NUT) { M.metal = true; M.spec = float3(.36, .35, .33) * (.6 + .7 * smudge); M.ax = M.ay = .12 + .20 * smoothstep(.4, .7, fbm(p.xy * 9)); }
        else if (m == PLUNGER) { M.metal = true; M.spec = float3(.56, .55, .54) * (.75 + .35 * fbm(p.xy * 14)); M.ax = M.ay = .05 + .10 * smoothstep(.45, .7, fbm(p.xy * 7 + 2)); }
        else if (m == CABLE) { M.base = .006; M.spec = .04; M.ax = M.ay = .32 + .1 * noise2(p.xy * 40); }
        else if (m == BEZEL) { M.base = .006; M.spec = .06; M.ax = M.ay = .18; }
        else if (m == LAMP || m == STRIP) { M.base = colourOf(k) * .012 + .004; M.spec = .06; M.ax = M.ay = .08; }
        else if (m == GLASSD) { M.base = .0018; M.spec = .04; M.ax = M.ay = .045 + .05 * smoothstep(.55, .75, smudge); }

        float3 X = normalize(abs(n.y) < .9 ? cross(float3(0, 1, 0), n) : cross(float3(0, 0, 1), n)), Y = cross(n, X);
        float cv = max(.02f, -dot(n, d));
        float3 F = M.spec + (1 - M.spec) * pow(1 - cv, 5.0f) * (1 - .8 * max(M.ax, M.ay));
        float pf = M.metal ? 1.0 : clamp(max(F.x, max(F.y, F.z)) * 1.5f, .1f, .9f);
        const float rough = .5 * (M.ax + M.ay); const bool wide = rough > .14;
        const auto brdf = [&](float3 l, float c) -> float3
        {
            float3 f = M.metal ? float3(0) : M.base / 3.14159;
            if (wide) { float3 hv = normalize(l - d); float nh = max(.01f, dot(n, hv)), th = (1 - nh * nh) / (nh * nh), a2 = rough * rough, vh = max(.01f, dot(l, hv));
                float D = exp(-th / a2) / (3.14159 * a2 * nh * nh * nh * nh), G = min(1.0f, min(2 * nh * cv / vh, 2 * nh * c / vh));
                f += (M.spec + (1 - M.spec) * pow(1 - vh, 5.0f)) * D * G / (4 * cv * c); }
            return f;
        };
        if (! M.metal || wide)
        {
            float t2; int m2;
            {   // the studio lamps
                int i = min(int(rnd(r) * 3), 2); Area L = softbox(i);
                float a = rnd(r) * 2 - 1, b = rnd(r) * 2 - 1; float3 l = L.c + L.u * a + L.v * b - p; float q = length(l); l /= q;
                float3 ln = cross(L.u, L.v); float area = 4 * length(ln); ln = normalize(ln); float c = dot(n, l);
                if (c > 0 && ! march(p + n * .004, l, q, t2, m2))
                    light += min(through * brdf(l, c) * c * L.e * smoothstep(1.0, .6, abs(a)) * smoothstep(1.0, .6, abs(b)) * abs(dot(ln, l)) * area * 3 / (q * q), 6.0f);
            }
            {   // the LEDs of the pedals light what is around them
                int i = min(int(rnd(r) * 6), 5), w = i / 2;
                float u = rnd(r) * 2 - 1;
                float3 at[6] = { float3(OD.x + .85 * u, OD.y - .20, ODT + .075), float3(OD.x, OD.y - .98, ODT + .16),
                                 float3(DL.x + 1.03 * u, DL.y - .30, DLT + .075), float3(DL.x + .98, DL.y - 1.45, DLT + .16),
                                 float3(RM.x + 1.38 * u, RM.y - .52, RMT + .075), float3(RM.x + 1.30, RM.y - 1.55, RMT + .17) };
                float3 l = at[i] - p; float q = length(l); l /= q; float c = dot(n, l);
                float power = ((P.on >> w) & 1) ? (i % 2 == 0 ? .17 : .08) : 0.0;
                if (c > 0 && (! march(p + n * .004, l, q - .02, t2, m2) || m2 == LAMP || m2 == STRIP))
                    light += min(through * brdf(l, c) * c * colourOf(w) * power * 6 / max(q * q, .05f), 3.0f);
            }
            if (m == BOARD)
            {   // a little spill round the sides of the boxes onto the board
                int w = pedalAt(p.x); float away = rbox2(p.xy - middle(w), halfOf(w), .26);
                if (away > 0) if ((P.on >> w) & 1) light += through * M.base * colourOf(w) * 1.1 * exp(-away * 2.0);
            }
        }
        camera = false;
        if (rnd(r) < pf)
        {
            float u1 = max(rnd(r), 1e-5f), u2 = rnd(r) * 6.2831853, g = sqrt(-log(u1));
            float3 hv = normalize(n + X * (M.ax * g * cos(u2)) + Y * (M.ay * g * sin(u2))), nd = reflect(d, hv);
            if (dot(nd, n) <= 0) nd = reflect(d, n);
            d = nd; through *= F / pf; sampled = wide; mirrorish = M.metal || ! wide;
        }
        else
        {
            float a = rnd(r) * 6.2831853, z = rnd(r), s = sqrt(z);
            d = normalize(X * (s * cos(a)) + Y * (s * sin(a)) + n * sqrt(1 - z)); through *= M.base * (1 - F) / (1 - pf); sampled = true; mirrorish = false;
        }
        o = p + n * .003;
        if (bounce > 2) { float q = clamp(max(through.x, max(through.y, through.z)), .05f, 1.0f); if (rnd(r) > q) break; through /= q; }
    }
    light = min(light * 1.12, 14.0f); if (any(isnan(light))) light = 0;
    float4 old = acc.read(id); acc.write(P.sample == 0 ? float4(light, 1) : old + float4(light, 1), id);
}
