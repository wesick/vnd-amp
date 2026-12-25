// VND by Vandal: the amp head, its back panel and the pedal deck. Path traced, no
// assets except the logo. The host puts "#define SCENE 0|1" (amp, pedals) and
// "#define VARIANT 0..12" (amp number, same order as in the plugin) in front.
#include <metal_stdlib>
using namespace metal;

struct Params { uint width, height, sample, pointers; float glow, angle, clampTo; float pad; };
enum { NONE, LEATHER, PLATE, STEEL, KNOB, KNOBTOP, POINTER, GLASS, HEATER, ANODE, MICA, BAKELITE, GRILLE, FLOOR, LED, CHASSIS, BLACKMETAL, BADGE, WALL, RUBBER, PANE, BACKPLATE, DISPLAY, PEDAL, LENS, ACCENT, PLAQUE, BULB, GUITAR, PEDALPLATE };

struct Rng { uint s; };
static float rnd(thread Rng& r) { r.s = r.s * 747796405u + 2891336453u; uint w = ((r.s >> ((r.s >> 28u) + 4u)) ^ r.s) * 277803737u; return float((w >> 22u) ^ w) * 2.3283064e-10f; }
static float hash1(float2 p) { p = fract(p * float2(123.34, 456.21)); p += dot(p, p + 45.32); return fract(p.x * p.y); }
static float noise2(float2 p) { float2 i = floor(p), f = fract(p); f = f * f * (3 - 2 * f);
    return mix(mix(hash1(i), hash1(i + float2(1, 0)), f.x), mix(hash1(i + float2(0, 1)), hash1(i + 1), f.x), f.y); }
static float fbm(float2 p) { float a = .5, s = 0; for (int i = 0; i < 4; ++i) { s += a * noise2(p); p = p * 2.03 + 17.1; a *= .5; } return s; }
static float leather(float2 p)
{
    p += .35 * float2(noise2(p * .9), noise2(p * .9 + 9));
    float2 i = floor(p), f = fract(p); float a = 9, b = 9;
    for (int y = -1; y <= 1; ++y) for (int x = -1; x <= 1; ++x)
    { float2 c = float2(x, y), o = float2(hash1(i + c), hash1(i + c + 31.7)); float d = length(c + o - f); if (d < a) { b = a; a = d; } else if (d < b) b = d; }
    return smoothstep(0.0, 0.55, b - a) * (1 - .35 * a);
}

static float3 turn(float3 p, float a) { float c = cos(a), s = sin(a); return float3(c * p.x + s * p.z, p.y, c * p.z - s * p.x); }

struct Look { float3 leather, plate, ink; float plateSpec; float3 glow; float2 crack; float cell; float3 pilot; float clear; };      // clear: extra space the grille leaves around the logo
constant Look LOOKS[13]
{
    { {.300, .275, .235}, {.330, .335, .340}, {.020, .020, .022}, .16, {1, .36, .09}, {-3.3, 8.2}, .56, {.10, .35, 1.0}, 0 },   // clean: bone
    { {.016, .0155, .0155}, {.400, .260, .095}, {.012, .010, .008}, .20, {1, .33, .07}, {-5.2, 2.3}, .44, {1.0, .28, .03}, 0.62f }, // brit: gold
    { {.080, .010, .012}, {.300, .262, .215}, {.016, .012, .012}, .16, {1, .30, .05}, {7.7, -3.1}, .50, {1.0, .16, .03}, 0.62f },   // solo: oxblood
    { {.018, .022, .034}, {.022, .023, .030}, {.600, .600, .660}, .05, {.62, .26, 1.0}, {-9.1, 5.5}, .40, {.55, .22, 1.0}, 0 }, // prog: night blue
    { {.014, .016, .015}, {.040, .060, .052}, {.560, .640, .590}, .06, {.12, .95, .48}, {12.3, 4.1}, .62, {.08, 1.0, .35}, 0 }, // bass: green
    { {.016, .0155, .0155}, {.300, .288, .270}, {.016, .016, .016}, .16, {1, .33, .07}, {.13, .07}, .50, {1.0, .055, .03}, 0 }, // us 51: the original
    { {.013, .013, .014}, {.085, .086, .090}, {.620, .600, .580}, .22, {1, .12, .035}, {-14.6, -6.2}, .36, {1.0, .03, .02}, 0.80f },// rectified: gunmetal
    // The V series, each with its name on the plate
    { {.022, .022, .023}, {.450, .415, .350}, {.014, .013, .012}, .22, {1, .40, .11}, {0, 0}, .19, {1.0, .62, .16}, 0 },            // clean: black, champagne, gold
    { {.050, .026, .014}, {.205, .066, .032}, {.700, .640, .560}, .16, {1, .32, .06}, {-6.7, -8.9}, .52, {1.0, .30, .04}, 1.0f },  // vrunch: brown and copper
    { {.017, .0155, .014}, {.440, .310, .120}, {.012, .009, .006}, .24, {1, .34, .08}, {0, 0}, .19, {1.0, .42, .06}, 0 },           // varshal: black and old gold
    { {.012, .012, .0125}, {.017, .017, .018}, {.720, .700, .670}, .06, {1, .24, .035}, {0, 0}, .19, {1.0, .20, .015}, 0 },          // veavy: all black, orange
    { {.014, .014, .015}, {.460, .470, .490}, {.012, .012, .014}, .30, {1, .20, .040}, {6.1, -12.4}, .38, {.15, .45, 1.0}, 0.80f }, // vesa: black and chrome
    { {.026, .015, .034}, {.036, .032, .042}, {.720, .700, .690}, .08, {1, .29, .05}, {0, 0}, .19, {1.0, .26, .03}, 0 },             // voldano: aubergine, orange
};
#ifdef BASSAMP
constant Look BASSLOOKS[4]
{
    { {.012, .012, .0125}, {.460, .470, .490}, {.012, .012, .014}, .28, {1, .30, .05}, {0, 0}, .19, {1.0, .20, .015}, 0 },   // voom: black and silver
    { {.020, .045, .060}, {.450, .415, .350}, {.014, .013, .012}, .20, {1, .40, .11}, {0, 0}, .19, {1.0, .62, .16}, 0 },     // velvet: deep blue and cream
    { {.050, .010, .010}, {.017, .017, .018}, {.720, .700, .670}, .06, {1, .34, .08}, {0, 0}, .19, {1.0, .06, .03}, 0 },     // vunk: oxblood and black
    { {.012, .016, .014}, {.022, .026, .024}, {.560, .720, .600}, .08, {.20, .95, .45}, {0, 0}, .19, {.08, 1.0, .35}, 0 },   // vault: black and green
};
#define LOOK BASSLOOKS[BASSAMP]
#else
#define LOOK LOOKS[VARIANT]
#endif

// The studio series: hexagonal mesh, a row of tubes in the middle, a plain plaque, and a wooden room of its own
#define STUDIO (VARIANT == 7 || VARIANT == 9 || VARIANT == 10 || VARIANT == 12)
struct Bulb { float3 at, colour; float radius; };
struct Room { float3 accent, woodA, woodB, floorTint; float board, grain; float3 key, fill, strip; float ambient; int lamps; Bulb bulb[4]; float guitar; float3 guitarPaint; };
#if VARIANT == 7      // clean: pale smoked oak, clear cool light, small glass globes
constant Room ROOM { {.95, .66, .32}, {.046, .027, .014}, {.150, .094, .049}, {1.7, 1.45, 1.2}, 1.45, 1.0, {.88, .92, .98}, {.85, .95, 1.1}, {1.0, 1.0, 1.0}, .34, 4,
    { { {-7.5, 3.15, -6.2}, float3(1, .72, .42) * 15, .22 }, { {-5.9, 3.75, -7.0}, float3(1, .72, .42) * 11, .18 }, { {7.3, 3.45, -6.4}, float3(1, .72, .42) * 15, .22 }, { {1.0, 1.4, -4.6}, float3(.72, .84, 1.0) * 34, .0 } }, 0, {0, 0, 0} };
#elif VARIANT == 9    // varshal: walnut, tungsten pendant, a sunburst guitar in the corner
constant Room ROOM { {.93, .60, .22}, {.060, .028, .012}, {.225, .108, .044}, {1.8, 1.35, 1.0}, 1.15, 1.2, {.74, .68, .58}, {.42, .36, .32}, {1.0, .82, .60}, .22, 2,
    { { {-7.05, 3.32, -5.4}, float3(1, .60, .26) * 64, .27 }, { {4.6, 1.5, -5.2}, float3(1, .50, .18) * 34, .0 } }, 
#ifdef BASSAMP
    0, {0, 0, 0} };
#else
    8.55, {.150, .050, .012} };
#endif
#elif VARIANT == 10   // veavy: charred black boards, orange light from behind the amp
constant Room ROOM { {.95, .27, .035}, {.010, .009, .009}, {.082, .069, .062}, {.85, .75, .70}, .85, 1.7, {.50, .52, .56}, {.50, .56, .66}, {.85, .90, 1.0}, .16, 2,
    { { {-3.6, 1.3, -5.6}, float3(1, .25, .035) * 125, .0 }, { {4.4, 1.5, -5.6}, float3(1, .20, .025) * 95, .0 } }, 0, {0, 0, 0} };
#else                 // voldano: red mahogany, violet wash on one side, an amber pendant on the other
constant Room ROOM { {.95, .31, .05}, {.050, .014, .010}, {.210, .068, .042}, {1.3, .8, .75}, 1.75, .9, {.54, .50, .54}, {.50, .42, .72}, {.95, .85, .95}, .18, 3,
    { { {7.00, 3.32, -5.4}, float3(1, .50, .17) * 60, .27 }, { {-5.8, 1.6, -5.4}, float3(.34, .14, .95) * 40, .0 }, { {.6, 1.8, -5.2}, float3(.42, .14, .60) * 14, .0 } }, 
#ifdef BASSAMP
    0, {0, 0, 0} };
#else
    -8.65, {.020, .016, .024} };
#endif
#endif

static float box(float3 p, float3 b, float r) { float3 q = abs(p) - b + r; return length(max(q, 0)) + min(max(q.x, max(q.y, q.z)), 0.0f) - r; }
static float box2(float2 p, float2 b, float r) { float2 q = abs(p) - b + r; return length(max(q, 0)) + min(max(q.x, q.y), 0.0f) - r; }
static float cylZ(float3 p, float r, float h, float e) { float2 d = float2(length(p.xy) - r, abs(p.z) - h) + e; return min(max(d.x, d.y), 0.0f) + length(max(d, 0)) - e; }
static float cylY(float3 p, float r, float h, float e) { return cylZ(p.xzy, r, h, e); }

constant float KY = -1.10, KSTEP = 1.10, KR = 0.31, WY = 0.90;
constant float2 WIN = float2(5.52, 1.12);
static float knobX(float i) { return (i - 3.5) * KSTEP - .12; }
static float knobIndex(float x) { return clamp(round((x + .12) / KSTEP + 3.5), 0.0f, 7.0f); }
static float knobAngle(float i) { return 1.5 * sin(i * 2.4 + 0.7); }

// Steel sheet fractured like the logo: struts follow the cracks, and the shards in the middle have fallen out
constant float CELL = LOOKS[VARIANT].cell;
static float2 shard(float2 i) { return i + .5 + .46 * (float2(hash1(i + 3.1), hash1(i + 47.3)) * 2 - 1); }
static bool fallen(float2 c)
{
    float2 q = c * CELL - LOOK.crack + float2(.13, .07);
    if (LOOK.clear > 0 && length(max(abs(q - float2(.0, -.10)) - float2(1.12, .86), 0.0f)) < LOOK.clear * CELL) return true;
    float edge = length(q / float2(4.55, 1.02));
    return edge < 1.0 + .16 * (hash1(floor(c * 7.0)) - .5);
}
static float cracks(float2 p)
{
#if STUDIO
    // perforated steel, honeycomb
    const float2 s6 = float2(1, 1.7320508); p /= CELL;
    float2 a = fract(p / s6) * s6 - s6 * .5, b = fract((p - s6 * .5) / s6) * s6 - s6 * .5, g = abs(dot(a, a) < dot(b, b) ? a : b);
    return (.5 - max(dot(g, s6 * .5), g.x) - .085) * CELL;
#else
    p /= CELL;
    float2 g = floor(p), best = 0; float md = 1e9;
    for (int y = -1; y <= 1; ++y) for (int x = -1; x <= 1; ++x) { float2 s = shard(g + float2(x, y)); float d = dot(s - p, s - p); if (d < md) { md = d; best = s; } }
    bool here = fallen(best); float strut = 1e9;
    for (int y = -2; y <= 2; ++y) for (int x = -2; x <= 2; ++x)
    {
        float2 s = shard(g + float2(x, y)); if (dot(s - best, s - best) < 1e-6) continue;
        float d = dot(.5 * (s + best) - p, normalize(s - best));
        if (! (here && fallen(s))) strut = min(strut, d);
    }
    float w = .062 + .035 * noise2(p * 1.7);
    return (strut - w) * CELL;
#endif
}

struct Tube { float3 q; float r, h; float turn; };
static Tube nearestTube(float3 p)
{
    float ax = abs(p.x), side = p.x < 0 ? 0 : 1;
    // back row: power tubes, front row: small preamp tubes
#if STUDIO
    const float3 T[5] { {0, -.10, 0}, {1.36, -.10, 0}, {2.72, -.10, 0}, {.68, .82, 1}, {2.04, .82, 1} };
#else
    const float3 T[5] { {1.72, -.10, 0}, {2.86, -.10, 0}, {4.00, -.10, 0}, {2.30, .82, 1}, {3.44, .82, 1} };
#endif
    Tube best { float3(1e3), 0, 0, 0 }; float bd = 1e9;
    for (int i = 0; i < 5; ++i)
    {
        float2 d = float2(ax - T[i].x, p.z - T[i].y); float r = T[i].z > .5 ? .215 : .375;
        float k = length(d) - r;
        if (k < bd) { bd = k; best.q = float3(d.x, p.y + .02, d.y); best.r = r; best.h = T[i].z > .5 ? .92 : 1.46; best.turn = (i * 1.3 + side * .8); if (STUDIO && i == 0) { best.q.x = p.x; best.turn = .35; } }
    }
    return best;
}

struct Hit { float d; int m; };
static void add(thread Hit& h, float d, int m) { if (d < h.d) { h.d = d; h.m = m; } }

#ifdef GREY
#define STUDIO_AMBIENT .55f
#elif STUDIO
#define STUDIO_AMBIENT ROOM.ambient
#else
#define STUDIO_AMBIENT 1.0f
#endif
constant float3 BACKKNOBS[5] { {2.72, 1.42, 0}, {4.42, 1.42, 0}, {2.72, .10, 0}, {4.42, .10, 0}, {2.72, -1.22, 0} };
constant float PEDALX[4] { -4.35, -1.45, 1.45, 4.35 };

static void knob(thread Hit& h, float3 q, float R)
{
    if (length(q.xy) > R + .25) { add(h, max(length(q.xy) - R - .15, 0.05f), NONE); return; }
    float a = atan2(q.y, q.x), k = R / .31;
    float side = R - .035 * clamp(q.z / .42, 0.0f, 1.0f) - .009 * smoothstep(-.2, .9, cos(a * 30)) * smoothstep(.05, .09, q.z) * smoothstep(.36 * k, .32 * k, q.z);
    add(h, cylZ(q - float3(0, 0, .20 * k), side, .20 * k, .022) * .75, KNOB);
    add(h, cylZ(q - float3(0, 0, .398 * k), R - .060, .006, .003), KNOBTOP);
#if STUDIO
    add(h, cylZ(q - float3(0, 0, .030), R + .035, .030, .014), ACCENT);
    add(h, max(cylZ(q - float3(0, 0, .400 * k), R - .036, .010, .005), -(length(q.xy) - (R - .070))), ACCENT);
#endif
}
static void screw(thread Hit& h, float3 s, float a)
{
    float2 t = float2(s.x * cos(a) + s.y * sin(a), s.y * cos(a) - s.x * sin(a));
    add(h, max(max(length(s * float3(1, 1, 1.9)) - .060, -s.z), -max(max(abs(t.x), abs(t.y)) - .022, -(s.z - .008))) * .8, STEEL);
}

#ifdef GREY
/** The back of every amp stands in front of plain grey paper that curves up behind it. */
static float paper(float3 p, float3 w) { float a = p.y + 2.90, b = w.z + 9.0, k = clamp(.5 + .5 * (b - a) / 5.0, 0.0f, 1.0f); return mix(b, a, k) - 5.0 * k * (1 - k); }
#endif
#if STUDIO
/** Everything in the room that is not the amp. It stays put while the amp turns. */
static void furniture(thread Hit& h, float3 w)
{
    // vertical boards with a groove between them
    float b = abs(fract(w.x / ROOM.board) - .5) * ROOM.board;
    add(h, (w.z + 9.0 - .05 * smoothstep(.0, .05, ROOM.board * .5 - b)) * .8, WALL);
    for (int i = 0; i < ROOM.lamps; ++i)
    {
        const float R = ROOM.bulb[i].radius; if (R <= 0) continue;
        float3 q = w - ROOM.bulb[i].at; float far = length(q - float3(0, .5, 0)) - 1.7;
        if (far > 1.0) { add(h, min(far, max(length(q.xz) - .1, .05f)), NONE); if (length(q.xz) > .4) continue; }
        add(h, length(q) - R, BULB);
        add(h, max(length(q.xz) - .022, -q.y), RUBBER);
        if (VARIANT == 7) { add(h, cylY(q - float3(0, R + .10, 0), .085, .13, .02), ACCENT); continue; }
        // enamel shade, open below
        float2 c = float2(length(q.xz), q.y); float y = clamp((c.y + .16) / 1.0, 0.0f, 1.0f), cone = mix(.98, .22, pow(y, .62));
        add(h, max(abs(c.x - cone) - .030, abs(c.y - .34) - .50) * .55, BLACKMETAL);
        add(h, cylY(q - float3(0, .92, 0), .26, .12, .06), BLACKMETAL);
        add(h, length(float2(c.x - .98, c.y + .16)) - .035, ACCENT);
    }
    if (ROOM.guitar != 0)
    {
        float3 q = w - float3(ROOM.guitar, -1.35, -8.1); float side = ROOM.guitar > 0 ? 1 : -1;
        float lean = side * .07; q.xy = float2(q.x * cos(lean) - q.y * sin(lean), q.y * cos(lean) + q.x * sin(lean)); q.x *= side;
        float bound = box(q - float3(0, 1.4, 0), float3(1.5, 4.2, .4), 0);
        if (bound > .4) { add(h, bound, NONE); return; }
        float body = length(q.xy - float2(0, -.45)) - 1.02, top = length((q.xy - float2(-.06, .62)) * float2(1, 1.05)) - .80;
        float k = clamp(.5 + .5 * (top - body) / .5, 0.0f, 1.0f); body = mix(top, body, k) - .5 * k * (1 - k);
        body = max(body, -(length(q.xy - float2(.62, 1.25)) - .44));
        float2 e = float2(body, abs(q.z) - .17) + .06; add(h, min(max(e.x, e.y), 0.0f) + length(max(e, 0)) - .06, GUITAR);
        add(h, box(q - float3(0, 2.35, .16), float3(.155, 1.85, .07), .03), RUBBER);
        add(h, box(q - float3(-.03, 4.62, .10), float3(.25, .48, .06), .05), GUITAR);
        add(h, max(length(float2(q.x + .33, q.y - 4.62 - .27 * clamp(round((q.y - 4.62) / .27), -1.0f, 1.0f))) - .055, abs(q.z - .10) - .04), RUBBER);
        add(h, box(float3(q.x, q.y + .30 - .62 * clamp(round((q.y + .30) / .62), 0.0f, 1.0f), q.z - .20), float3(.40, .11, .03), .02), RUBBER);
    }
}
#endif

static Hit mapPedals(float3 p, float angle)
{
    Hit h { 1e9, NONE };
    add(h, p.y + 2.90, FLOOR);
#if STUDIO
    furniture(h, turn(p, -angle));
#else
    add(h, turn(p, -angle).z + 9.0, WALL);
#endif
    float bound = box(p - float3(0, -.1, 0), float3(6.6, 3.0, 1.6), 0);
    if (bound > .4) { add(h, bound, NONE); return h; }
    // Deck: black frame with aluminium rails
    float3 q = p - float3(0, -.14, -.42);
    add(h, max(box(q, float3(6.25, 2.62, .20), .10), -box(q, float3(6.02, 2.40, 1), .06)), STUDIO ? LEATHER : BLACKMETAL);
#if STUDIO
    add(h, length(float2(abs(box2(q.xy, float2(6.035, 2.415), .06)), q.z - .205)) - .024, ACCENT);
#endif
    float ry = q.y - .96 * clamp(round(q.y / .96), -2.0f, 2.0f);
    add(h, box(float3(q.x, ry, q.z), float3(6.1, .34, .07), .03), BLACKMETAL);
    add(h, box(p - float3(0, -2.80, -.42), float3(6.0, .10, .55), .05), RUBBER);

#ifdef BASSAMP
    {
        bool rack = p.y > .34;
        float2 centre = rack ? float2(0, 1.40) : float2(0, -1.02), half_ = rack ? float2(5.85, .92) : float2(4.45, 1.34);
        q = p - float3(centre, 0);
        add(h, box(q - float3(0, 0, .18), float3(half_, .46), rack ? .05 : .13), PEDAL);
        add(h, box(q - float3(0, 0, .640), float3(half_ - .085, .014), .008), PEDALPLATE);
        add(h, length(float2(abs(box2(q.xy, half_ - .075, .05)), q.z - .648)) - .017, ACCENT);
        float3 f = q - float3(0, 0, .64);
        if (rack)
        {
            // a 19 inch unit: ears with two slotted bolts each side, eight knobs in a line, a button and a lamp
            screw(h, float3(abs(q.x) - 5.52, abs(q.y) - .55, q.z - .64), p.x * 4 + p.y);
            add(h, box(float3(abs(f.x) - 5.22, f.y, f.z), float3(.012, .80, .02), .004), BLACKMETAL);
            for (int k = 0; k < 8; ++k) knob(h, f - float3(-2.95 + .96 * k, .10, 0), .30);
            float3 s = f - float3(4.62, .18, 0);
            add(h, cylZ(s, .17, .05, .02), STEEL);
            add(h, cylZ(s - float3(0, 0, .09), .11, .07, .03), STEEL);
            float3 l = f - float3(4.62, -.38, 0);
            add(h, max(cylZ(l, .10, .035, .012), -(length(l.xy) - .072)), STEEL);
            add(h, length(l * float3(1, 1, .8)) - .068, LENS);
        }
        else
        {
            screw(h, float3(abs(q.x) - 4.20, abs(q.y) - 1.10, q.z - .64), p.x * 4 + p.y);
            for (int k = 0; k < 7; ++k) knob(h, p - float3(-3.3 + 1.1 * k, -.78, .64), .31);
            float3 s = p - float3(0, -1.90, .64);
            float hexagon = max(abs(s.x) * .866 + abs(s.y) * .5, abs(s.y)) - .25;
            add(h, max(hexagon, abs(s.z) - .06), STEEL);
            add(h, cylZ(s, .19, .13, .02), STEEL);
            add(h, cylZ(s - float3(0, 0, .16), .165, .14, .05), STEEL);
            float3 l = p - float3(1.1, -1.90, .64);
            add(h, max(cylZ(l, .10, .035, .012), -(length(l.xy) - .072)), STEEL);
            add(h, length(l * float3(1, 1, .8)) - .068, LENS);
        }
        return h;
    }
#endif
    int i = int(clamp(round(p.x / 2.9 + 1.5), 0.0f, 3.0f));
    q = p - float3(PEDALX[i], -.10, 0);
    add(h, box(q - float3(0, 0, .18), float3(1.27, 2.22, .46), .13), PEDAL);
#if STUDIO
    // a brushed, anodised faceplate set into every box: its own dark colour, the edges of the amp
    add(h, box(q - float3(0, 0, .640), float3(1.185, 2.135, .014), .008), PEDALPLATE);
    add(h, length(float2(abs(box2(q.xy, float2(1.195, 2.145), .05)), q.z - .648)) - .017, ACCENT);
#endif
    screw(h, float3(abs(q.x) - 1.10, abs(q.y) - 2.04, q.z - .64), p.x * 4 + p.y);
    float3 f = q - float3(0, 0, .64);
    if (i == 3) { f.x = abs(f.x) - .56; knob(h, f - float3(0, 1.30, 0), .31); }
    else
    {
        float3 g = f; g.x = abs(g.x) - .56; knob(h, g - float3(0, 1.45, 0), .27);
        if (i == 2) knob(h, g - float3(0, .26, 0), .27); else knob(h, f - float3(0, .26, 0), .27);
    }
    f = q - float3(0, 0, .64);
    if (i >= 2)
    {
        float3 w = f - float3(0, i == 3 ? .20 : -.68, 0);
        add(h, max(box(w, float3(.92, .20, .035), .03), -box(w - float3(0, 0, .04), float3(.87, .15, .03), .01)), BLACKMETAL);
        add(h, box(w, float3(.88, .16, STUDIO ? .022 : .012), .004), DISPLAY);
    }
    float3 s = f - float3(0, -1.62, 0);
    float hexagon = max(abs(s.x) * .866 + abs(s.y) * .5, abs(s.y)) - .25;
    add(h, max(hexagon, abs(s.z) - .06), STEEL);
    add(h, cylZ(s, .19, .13, .02), STEEL);
    add(h, cylZ(s - float3(0, 0, .16), .165, .14, .05), STEEL);
    float3 l = f - float3(.84, -1.62, 0);
    add(h, max(cylZ(l, .10, .035, .012), -(length(l.xy) - .072)), STEEL);
    add(h, length(l * float3(1, 1, .8)) - .068, LENS);
    // patch leads between the boxes
    float3 c = p - float3(0, .95, .12); c.x = abs(c.x) < 1.45 ? c.x : abs(c.x) - 2.9;
    if (abs(p.x) < 4.2) { add(h, max(length(c.yz) - .10, abs(c.x) - .22), STEEL); add(h, max(length(c.yz) - .135, abs(c.x) - .10), RUBBER); }
    return h;
}

static Hit map(float3 p, texture2d<float> badge, bool glass, float angle)
{
#if SCENE == 1
    return mapPedals(p, angle);
#else
    Hit h { 1e9, NONE };
#ifdef GREY
    add(h, paper(p, turn(p, -angle)), WALL);
#else
    add(h, p.y + 2.90, FLOOR);
#endif
#if defined(GREY)
#elif STUDIO
    furniture(h, turn(p, -angle));
#else
    add(h, turn(p, -angle).z + 9.0, WALL);
#endif
    float bound = box(p, float3(6.6, 3.5, 2.3), 0);
    if (bound > .5) { add(h, bound, NONE); return h; }

    // Shell
    float shell = box(p, float3(6.10, 2.60, 1.8), .20);
    float opening = box(p - float3(0, 0, 1.8), float3(5.74, 2.22, .22), .14);
    float cavity = box(p - float3(0, WY + .02, .15), float3(5.55, 1.16, 1.55), .05);
    float3 pb = float3(-p.x, p.y, -p.z);
    float backOpen = box(pb - float3(0, 0, 1.8), float3(5.74, 2.22, .22), .14);
    opening = min(opening, backOpen);
    add(h, max(max(shell, -opening), -cavity), LEATHER);
    if (p.z < -1.2)
    {
        add(h, box(pb - float3(0, 0, 1.56), float3(5.72, 2.20, .04), .015), BACKPLATE);
        float3 b = pb - float3(0, 0, 1.60);
        screw(h, float3(abs(b.x) - 5.55, abs(b.y) - 2.04, b.z), p.x * 3 + p.y);
        float3 w = b - float3(-1.86, 0, 0);
        add(h, max(box(w, float3(3.46, 1.94, .05), .06), -box(w - float3(0, 0, .06), float3(3.36, 1.84, .05), .03)), BLACKMETAL);
        add(h, box(w, float3(3.40, 1.88, .012), .004), DISPLAY);
        for (int i = 0; i < 5; ++i) knob(h, b - BACKKNOBS[i], .31);
        float3 s = b - float3(4.42, -1.22, 0);
        add(h, cylZ(s, .24, .05, .015), STEEL); add(h, cylZ(s, .155, .10, .02), LENS);
    }
    add(h, max(max(box(p, float3(6.0, 2.5, 1.7), .1), -(box(p - float3(0, WY + .02, .15), float3(5.52, 1.13, 1.52), .05))), max(p.z - 1.55, -(p.z + 1.45))), CHASSIS);

    // Corners: small black steel caps with one screw
    {
        float3 c = abs(p) - float3(6.10, 2.60, 1.8);
        float outer = box(p, float3(6.125, 2.625, 1.825), .21);
        add(h, max(max(outer, (length(c + .10) - .44)), -(opening - .06)), STUDIO && VARIANT < 10 ? ACCENT : BLACKMETAL);
        float3 s = c + float3(.20, .20, -.012); add(h, max(length(s * float3(1, 1, 1.5)) - .052, -s.z), STEEL);
    }
    add(h, cylY(float3(abs(p.x) - 5.0, p.y + 2.74, abs(p.z) - 1.15), .26, .16, .05), RUBBER);
    // Strap handle
    {
        float3 q = p - float3(0, 2.60, 0); float x = abs(q.x);
        float arch = .27 * (1 - pow(min(x / 1.72, 1.0f), 3.2f));
        if (x < 2.4) add(h, box(float3(q.x, q.y - arch - .03, q.z), float3(1.80, .055 + .03 * (1 - x / 2.0), .27), .05) * .75, LEATHER);
        add(h, box(float3(x - 1.80, q.y - .055, q.z), float3(.17, .055, .31), .05), STUDIO ? ACCENT : BLACKMETAL);
        add(h, max(length(float3(x - 1.80, q.y - .11, q.z - .12)) - .05, -(q.y - .11)), STEEL);
    }

    // Faceplate
    float3 fp = p - float3(0, -1.22, 1.60);
    add(h, box(fp, float3(5.70, .94, .04), .015), PLATE);
    {
        float3 s = float3(abs(fp.x) - 5.55, abs(fp.y) - .79, fp.z - .04);
        float a = p.x * 3 + p.y; float2 t = float2(s.x * cos(a) + s.y * sin(a), s.y * cos(a) - s.x * sin(a));
        add(h, max(max(length(s * float3(1, 1, 1.9)) - .060, -s.z), -max(max(abs(t.x), abs(t.y)) - .022, -(s.z - .008))) * .8, STEEL);
    }

#if STUDIO
    if (p.z > 1.3)
    {
        // a thin bead around the opening, a line between mesh and plate, screws on the mesh
        float2 bead = float2(abs(box2(p.xy, float2(5.70, 2.18), .12)), p.z - 1.66);
        add(h, length(bead) - .026, ACCENT);
        add(h, box(p - float3(0, -.262, 1.62), float3(5.62, .020, .045), .008), ACCENT);
        screw(h, float3(abs(p.x) - 5.46, abs(p.y - WY) - 1.06, p.z - 1.61), p.x * 3 + p.y);
    }
#endif
    // Knobs: slim turned aluminium, a skirt with fine flutes
    {
        float i = knobIndex(p.x);
        if (p.z > 1) knob(h, p - float3(knobX(i), KY, 1.64), KR);
    }
    {   // jack, toggle, pilot light
        float3 q = p - float3(-5.02, KY, 1.64);
        add(h, max(max(max(abs(q.x) * .866 + abs(q.y) * .5, abs(q.y)) - .165, abs(q.z) - .045), -(length(q.xy) - .09)), STEEL);
        add(h, max(cylZ(q, .125, .085, .012), -(length(q.xy) - .080)), STEEL);
        add(h, cylZ(q, .085, .01, .002), RUBBER);
        float3 s = p - float3(4.62, KY, 1.64);
        add(h, cylZ(s, .12, .04, .012), STEEL);
        float3 l = float3(s.x, s.y * .90 - s.z * .43, s.z * .90 + s.y * .43);
        add(h, cylZ(l - float3(0, 0, .17), .032 + .035 * clamp(l.z / .36, 0.0f, 1.0f), .18, .03) * .8, STEEL);
        float3 j = p - float3(5.08, KY, 1.64);
        add(h, max(cylZ(j, .092, .035, .012), -(length(j.xy) - .066)), STEEL);
        add(h, length(j * float3(1, 1, .8)) - .064, LED);
    }

    // Behind the window
    add(h, box(p - float3(0, -.16, .30), float3(5.5, .10, 1.24), .02), CHASSIS);
    if (p.y > -.25 && p.y < 2.1 && p.z < 1.6)
    {
        // a transformer at each end
        float3 q;
        q = float3(abs(p.x) - 4.98, p.y - .42, p.z + .30); add(h, box(q, float3(.34, .46, .46), .05), BLACKMETAL);

        Tube t = nearestTube(p); q = t.q; float R = t.r, H = t.h, big = step(.3, R);
        if (length(q.xz) < R + .12)
        {
            float foot = mix(.05, .26, big);
            add(h, cylY(q - float3(0, foot * .5 - .02, 0), R * mix(.98, .90, big), foot * .5, .02), BAKELITE);
            if (big > .5) add(h, cylY(q - float3(0, foot - .03, 0), R * .925, .025, .008), STEEL);
            if (glass)
            {
                // shoulders and dome, a little narrower at the foot
                float y = q.y - foot, rr = R * (1 - .10 * smoothstep(.30, .0, y));
                float g = cylY(q - float3(0, foot + H * .5 - .06, 0), rr, H * .5, R * .80);
                float nip = length((q - float3(0, foot + H - .055, 0)) * float3(1, .55, 1)) - .045 * (1 - .5 * big);
                add(h, max(min(g, nip), -(y - .0)) * .9, GLASS);
            }
            float ca = cos(t.turn), sa = sin(t.turn);
            float3 a = float3(q.x * ca - q.z * sa, q.y - foot - H * .44, q.x * sa + q.z * ca);
            // grey anode: flattened box, side wings, pressed ribs
            float ph = H * .255;
            float rib = .010 * smoothstep(.3, .9, cos(a.y * 34)) * step(abs(a.y), ph * .8);
            float an = box(a, float3(R * .50, ph, R * .34) + float3(0, 0, rib), .035);
            an = min(an, box(a, float3(R * .74, ph * .96, .010), .004));
            an = max(an, -(box(float3(a.x, abs(a.y) - ph * .5, a.z), float3(.030, ph * .30, 1), .014)));
            add(h, an * .85, ANODE);
            add(h, cylY(float3(a.x, abs(a.y) - ph - .055, a.z), R * .80, .007, .003), MICA);
            add(h, cylY(float3(abs(a.x) - R * .60, a.y, a.z), .012, ph + .15, .004), STEEL);
            float ring = length(float2(length(float2(a.x, a.z)) - R * .34, a.y - ph - .20)) - .012; add(h, ring, STEEL);
            // cathode ends and the slit in the anode are all one sees of the heater
            add(h, cylY(float3(abs(a.x) - R * .15, abs(a.y) - ph - .030, a.z), .022, .036, .008), HEATER);
            add(h, cylY(float3(a.x, a.y, a.z), .026, ph, .008), HEATER);
        }
    }

    // Fractured sheet, thin frame
    {
        float3 g = p - float3(0, WY, 1.585);
        float sheet = abs(g.z) - .022;
        float frame = box2(g.xy, WIN + .14, .10);
        if (max(sheet, frame) < .10)
        {
            float c = min(cracks(g.xy + LOOK.crack), -box2(g.xy, WIN, .08));
            float d = max(max(sheet, frame), c);
            // bevel so the cut edges catch light
            d = max(d, (c + abs(g.z)) * .707 - .010);
            add(h, d * .8, GRILLE);
        }
        else add(h, max(sheet, frame) - .04, NONE);
        if (glass) add(h, box(p - float3(0, WY, 1.50), float3(5.52, 1.12, .008), .002), PANE);
    }
    // Badge: VND by Vandal, thin metal letters on the glass
    {
        constexpr sampler s(filter::linear, address::clamp_to_edge);
#if STUDIO
        float3 q = p - float3(-4.18, WY, 1.63); float b = box(q, float3(1.02, .52, .06), 0);
        if (b < .08) add(h, box(q, float3(.98, .48, .024), .018), PLAQUE);
        q.z -= .036;
        if (b < .08)
        {
            float d2 = badge.sample(s, float2(.5 + q.x / 2.4, .5 - q.y / 2.0)).a;
            float d = max(d2, abs(q.z) - .016); d = max(d, (d2 + abs(q.z)) * .707 - .010);
            add(h, d * .8, BADGE);
        }
        else add(h, b, NONE);
#else
        float3 q = p - float3(0, WY, 1.56); float b = box(q, float3(1.12, .92, .05), 0);
        if (b < .08)
        {
            float d2 = badge.sample(s, float2(.5 + q.x / 2.4, .5 - q.y / 2.0)).a;
            float d = max(d2, abs(q.z) - .035); d = max(d, (d2 + abs(q.z)) * .707 - .020);
            add(h, d * .8, BADGE);
        }
        else add(h, b, NONE);
#endif
    }
    return h;
#endif
}

static float3 normalAt(float3 p, texture2d<float> b, bool glass, float ang)
{
    const float e = .0011; const float2 k = float2(1, -1);
    return normalize(k.xyy * map(p + k.xyy * e, b, glass, ang).d + k.yyx * map(p + k.yyx * e, b, glass, ang).d
                   + k.yxy * map(p + k.yxy * e, b, glass, ang).d + k.xxx * map(p + k.xxx * e, b, glass, ang).d);
}
static bool march(float3 o, float3 d, float far, texture2d<float> b, bool glass, float ang, thread float& t, thread int& m)
{
    t = .002;
    for (int i = 0; i < 190; ++i)
    {
        Hit h = map(o + d * t, b, glass, ang);
        if (h.m != NONE && h.d < .0005 + t * .00003) { m = h.m; return true; }
        t += max(h.d * .92f, .0007f);
        if (t > far) return false;
    }
    m = map(o + d * t, b, glass, ang).m; return m != NONE;
}

// One big window-like softbox high on the left, a dim one on the right, nothing else
struct Light { float3 c, u, v, e; };
static Light studioLight(int i)
{
    if (i == 0) return { float3(-8.5, 9.5, 12), float3(4.6, 0, 3.4), float3(-1.0, 3.0, 1.4), float3(1.0, .955, .89) * 24 };
    if (i == 2) return { float3(-4.6, 1.6, 17), float3(.32, 0, .10), float3(0, 2.6, 0), float3(1, .97, .92) * 30 };
    return { float3(12, 4.0, 9), float3(1.1, 0, -1.6), float3(0, 4.2, 0), float3(.74, .86, 1.0) * 13 };
}
static Light lightAt(int i, float a) { Light L = studioLight(i);
#ifdef GREY
    L.e *= i == 0 ? .85f : i == 1 ? .75f : 1.0f;
#elif STUDIO
    L.e *= i == 0 ? ROOM.key : i == 1 ? ROOM.fill : ROOM.strip;
#endif
    L.c = turn(L.c, a); L.u = turn(L.u, a); L.v = turn(L.v, a); return L; }
static float3 lightSeen(float3 o, float3 d, float tmax, float ang)
{
    float3 e = 0;
    for (int i = 0; i < 3; ++i)
    {
        Light L = lightAt(i, ang); float3 n = normalize(cross(L.u, L.v)); float t = dot(L.c - o, n) / dot(d, n);
        if (t <= 0 || t > tmax) continue;
        float3 q = o + d * t - L.c; float a = dot(q, L.u) / dot(L.u, L.u), b = dot(q, L.v) / dot(L.v, L.v);
        e += L.e * smoothstep(1.0, .75, abs(a)) * smoothstep(1.0, .75, abs(b));
    }
    return e;
}
static float3 room(float3 d) { return STUDIO_AMBIENT * (mix(float3(.025, .023, .022), float3(.12, .12, .127), smoothstep(-.3, .9, d.y)) + float3(.12, .113, .102) * smoothstep(.2, 1.0, d.z)); }

struct Mat { float3 base, spec; float ax, ay; float3 emit; bool metal; };
static float3 basisX(float3 n) { return normalize(abs(n.y) < .9 ? cross(float3(0, 1, 0), n) : cross(float3(0, 0, 1), n)); }

kernel void render(texture2d<float, access::read_write> acc [[texture(0)]], texture2d<float> print [[texture(1)]], texture2d<float> badge [[texture(2)]], texture2d<float> print2 [[texture(3)]],
                   constant Params& P [[buffer(0)]], uint2 id [[thread_position_in_grid]])
{
    Rng r { id.x + id.y * P.width }; rnd(r); r.s ^= P.sample * 2654435769u; rnd(r); r.s += P.sample; rnd(r);
    constexpr sampler smp(filter::linear, address::clamp_to_zero);
    const float A = P.angle;

    const float focus = SCENE == 1 ? 26.25 : 25.35;
    float2 px = (float2(id) + float2(rnd(r), rnd(r))) / float2(P.width, P.height) * 2 - 1;
    float aspect = float(P.width) / float(P.height);
#ifdef GREY
    px = px / 1.1 + float2(0, .0443);      // a little closer, the same as stage::closer in the plugin
#endif
    const float back = 4.5 * abs(sin(A));       // the camera steps back while the amp turns, so it stays in the picture
    float3 eye = float3(0, 2.3, 27 + back), look = float3(0, .04, 0);
    float3 fw = normalize(look - eye), rt = normalize(cross(fw, float3(0, 1, 0))), up = cross(rt, fw);
    float halfW = 6.95 / 25.4;
    float3 d = normalize(fw + rt * px.x * halfW - up * px.y * halfW / aspect), o = eye;
    {   // lens: sharp on the faceplate, background falls off
        float a = rnd(r) * 6.2831853, q = sqrt(rnd(r)) * (STUDIO ? .13 : .30); float3 f = o + d * ((focus + back) / dot(d, fw));
        o += (rt * cos(a) + up * sin(a)) * q; d = normalize(f - o);
    }
    o = turn(o, A); d = turn(d, A);

    float3 light = 0, through = 1; bool glass = true, direct = true, camera = true, sampled = false;
    for (int bounce = 0; bounce < 7; ++bounce)
    {
        float t; int m = NONE; bool hit = march(o, d, 90, badge, glass, A, t, m);
        if (direct && ! camera && ! sampled) light += through * min(lightSeen(o, d, hit ? t : 1e6, A), 26.0f);
        if (! hit) { light += through * room(turn(d, -A)); break; }
        float3 p = o + d * t, n = normalAt(p, badge, glass, A); if (dot(n, d) > 0) n = -n;

        if (m == GLASS || m == PANE)
        {
            float cs = max(0.0f, -dot(n, d)), fr = .04 + .96 * pow(1 - cs, 5.0f);
            if (m == PANE)
            {
                float smudge = fbm(p.xy * 1.3 + 4); fr *= .55;
                if (rnd(r) < fr) { float3 j = float3(rnd(r) - .5, rnd(r) - .5, 0) * .03 * smudge; d = normalize(reflect(d, normalize(n + j))); o = p + n * .003; direct = true; camera = false; sampled = true; }
                else { o = p + d * .012; through *= float3(.90, .90, .89); }
                continue;
            }
            Tube tb = nearestTube(p); float y = (tb.q.y - (tb.r > .3 ? .26 : .05)) / tb.h;
            float getter = smoothstep(.80, .93, y + .03 * noise2(p.xz * 9)) * .82;
            if (rnd(r) < max(fr, getter)) { d = reflect(d, n); o = p + n * .003; if (getter > fr) through *= float3(.46, .45, .44); direct = true; camera = false; sampled = false; }
            else { glass = false; o = p + d * .002; light += through * LOOK.glow * .045 * smoothstep(.95, .3, y) * P.glow; through *= mix(float3(.93, .92, .90), float3(.35, .25, .16), smoothstep(.70, .86, y) * .6); }
            continue;
        }

        Mat M { float3(.03), float3(.04), .3, .3, float3(0), false };
        float dust = smoothstep(.62, .80, fbm(p.xz * 3 + p.y)) * max(0.0f, n.y);
        if (m == LEATHER)
        {
            float2 uv = abs(n.z) > .6 ? p.xy : abs(n.y) > .6 ? p.xz : p.zy; const float s = STUDIO ? 14.5 : 21, e = .008;
            float c0 = leather(uv * s), cx = leather((uv + float2(e, 0)) * s), cy = leather((uv + float2(0, e)) * s);
            float3 X = basisX(n), Y = cross(n, X); n = normalize(n - (X * (cx - c0) + Y * (cy - c0)) * (STUDIO ? .62 : .42));
            float wear = fbm(uv * 2.1);
            M.base = LOOK.leather * (.55 + .45 * c0) * (.8 + .5 * wear) + dust * .02; M.ax = M.ay = (STUDIO ? .28 : .36) + .14 * wear; M.spec = STUDIO ? .058 : .038;
        }
        else if (m == PLATE)
        {
            float fine = fbm(float2(p.x * 1.1, p.y * 210)) - .5, cloud = fbm(p.xy * float2(.7, 1.6) + 3) - .5;
            M.spec = LOOK.plateSpec * mix(float3(1), LOOK.plate / max(LOOK.plate.r, max(LOOK.plate.g, LOOK.plate.b)), .7);
            M.base = LOOK.plate * (1 + .16 * fine + .14 * cloud);
            M.ax = .16 + .05 * cloud; M.ay = .36 + .08 * cloud; n = normalize(n + float3(0, fine * .05, 0));
            float ink = print.sample(smp, float2((p.x + 6) / 12, (-.2 - p.y) / 2.0)).r;
            if (n.z > .7 && rnd(r) < ink * .96) { M.ax = M.ay = .45; M.base = LOOK.ink; M.spec = .04; }
        }
        else if (m == BACKPLATE)
        {
            float fine = fbm(float2(p.x * 1.1, p.y * 210)) - .5, cloud = fbm(p.xy * float2(.7, 1.6) + 3) - .5;
            M.base = float3(.024, .0238, .0245) * (1 + .3 * fine + .4 * cloud); M.spec = .06; M.ax = .24; M.ay = .38;
            if (rnd(r) < print2.sample(smp, float2((6 - p.x) / 12, (2.4 - p.y) / 4.8)).r * .96) { M.base = float3(.58, .56, .53); M.spec = .03; M.ax = M.ay = .45; }
        }
        else if (m == DISPLAY)   { M.base = .003; M.spec = .035; M.ax = M.ay = .16; }
        else if (m == LENS)      { M.base = float3(.035, .006, .006); M.spec = .05; M.ax = M.ay = .16; }
        else if (m == PEDAL)
        {
            const float3 paint[4] { {.030, .062, .105}, {.026, .088, .040}, {.150, .014, .012}, {.215, .195, .165} };
            int i = int(clamp(round(p.x / 2.9 + 1.5), 0.0f, 3.0f));
            float2 uv = abs(n.z) > .6 ? p.xy : abs(n.y) > .6 ? p.xz : p.zy;
            float h0 = noise2(uv * 34), hx = noise2(uv * 34 + float2(.2, 0)), hy = noise2(uv * 34 + float2(0, .2));
            float3 X = basisX(n), Y = cross(n, X); n = normalize(n - (X * (hx - h0) + Y * (hy - h0)) * .16);       // hammered paint
            float chip = smoothstep(.70, .74, fbm(uv * 5 + i * 9)) * smoothstep(1.02, 1.16, max(abs(p.x - PEDALX[i]), (abs(p.y + .1) - .95)));
            M.base = mix(paint[i] * (.85 + .3 * fbm(uv * 2)), float3(.20, .19, .18), chip * .6); M.spec = .05; M.ax = M.ay = .20;
            if (STUDIO) M.base *= .55;
            float ink = p.z > .5 && ! STUDIO ? print2.sample(smp, float2((p.x + 6) / 12, (2.4 - p.y) / 4.8)).r : 0;
            if (rnd(r) < ink) { M.base = i == 3 ? float3(.010) : float3(.66, .64, .60); M.spec = .04; M.ax = M.ay = .4; }
        }
        else if (m == STEEL)     { M.metal = true; M.spec = float3(.52, .51, .50); M.ax = M.ay = .16 + .10 * noise2(p.xy * 9); }
        else if (m == KNOB)      { M.base = .013; M.spec = .045; M.ax = M.ay = .27; }
        else if (m == KNOBTOP)
        {
            float2 q = p.xy - float2(knobX(knobIndex(p.x)), KY);
#if SCENE == 0
            if (p.z < 0) { float bd = 9; float2 w = float2(-p.x, p.y); for (int i = 0; i < 5; ++i) { float2 e = w - BACKKNOBS[i].xy; if (length(e) < bd) { bd = length(e); q = e; } } }
#else
            { int i = int(clamp(round(p.x / 2.9 + 1.5), 0.0f, 3.0f)); float2 e = p.xy - float2(PEDALX[i], -.1); float y = i == 3 ? 1.30 : e.y > .9 ? 1.45 : .26;
              q = float2((i < 2 && y < 1) ? e.x : abs(e.x) - .56, e.y - y); }
#endif
            float2 dir = normalize(q + 1e-5);
            M.metal = true; M.spec = float3(.075, .074, .073); M.ax = M.ay = .24;
            n = normalize(n + float3(dir * ((fbm(float2(length(q) * 190, 1)) - .5) * .16), 0));
        }
        else if (m == POINTER)   { M.base = float3(.74, .72, .68); M.ax = M.ay = .4; }
        else if (m == HEATER)    { if (direct) light += through * LOOK.glow * 9 * P.glow; break; }
        else if (m == ANODE)     { M.base = float3(.105, .102, .100); M.spec = float3(.12); M.ax = M.ay = .38;
            Tube tb = nearestTube(p); float y = (tb.q.y - (tb.r > .3 ? .26 : .05)) / tb.h - .44;
            M.emit = LOOK.glow * .85 * (.85 * exp(-pow((abs(y) - .27) / .085, 2.0f)) + .09) * P.glow; }
        else if (m == MICA)      { M.base = float3(.40, .35, .28); M.ax = M.ay = .3; M.emit = LOOK.glow * .27 * P.glow; }
        else if (m == BAKELITE)  { M.base = float3(.013, .010, .009); M.ax = M.ay = .18; }
        else if (m == GRILLE)    { float c = fbm(p.xy * 5); M.base = float3(.017, .0165, .0165); M.spec = float3(.055); M.ax = M.ay = .30 + .16 * c; }
        else if (m == CHASSIS)   { M.metal = true; M.spec = float3(.17, .165, .16) * (.7 + .5 * fbm(p.xz * 2)); M.ax = M.ay = .24; if (p.z < -1 || n.y < .5) { M.metal = false; M.base = .018; M.ax = M.ay = .4; } }
        else if (m == BLACKMETAL){ M.base = .014; M.spec = .05; M.ax = M.ay = .30 + .10 * fbm(p.xy * 4); }
        else if (m == RUBBER)    { M.base = .014; M.ax = M.ay = .5; }
        else if (m == BADGE)
        {
            float3 q = p - float3(0, WY, 1.56); float3 c = badge.sample(smp, float2(.5 + q.x / 2.4, .5 - q.y / 2.0)).rgb;
#if STUDIO
            M.metal = true; M.spec = VARIANT < 10 ? ROOM.accent * .92 : float3(.80, .77, .73); M.ax = M.ay = .20;
            if (VARIANT >= 10 && p.y < WY - .10) M.spec = ROOM.accent * 1.05;
#else
            if (q.y > -.06) { M.metal = true; M.spec = float3(.74, .72, .69); M.ax = M.ay = .20; }
            else   // enamel in the logo's own colours, on dark metal
            { M.base = c * .85 + .016; M.spec = .06 + .10 * (1 - max(c.r, max(c.g, c.b))); M.ax = M.ay = .20; M.emit = float3(c.r * c.r, c.g * .2, c.b * .2) * .16; }
#endif
        }
#if STUDIO
        else if (m == ACCENT)    { M.metal = true; M.spec = ROOM.accent * (.80 + .16 * noise2(p.xy * 7)); M.ax = M.ay = .20 + .08 * noise2(p.xy * 11 + 3); }
        else if (m == PEDALPLATE)
        {
            float fine = fbm(float2(p.x * 1.1, p.y * 210)) - .5, cloud = fbm(p.xy * float2(.7, 1.6) + 3) - .5;
            const float3 anodised[4] { {.013, .027, .050}, {.012, .032, .019}, {.066, .009, .008}, {.032, .030, .028} };
#ifdef BASSAMP
            const float3 dye = p.y > .34 ? float3(.010, .010, .011) : float3(.018, .020, .022);
#else
            const float3 dye = anodised[int(clamp(round(p.x / 2.9 + 1.5), 0.0f, 3.0f))];
#endif
            M.spec = .10 * mix(float3(1), dye / max(dye.r, max(dye.g, dye.b)), .75);
            M.base = dye * (1 + .16 * fine + .14 * cloud); M.ax = .18 + .05 * cloud; M.ay = .36 + .08 * cloud; n = normalize(n + float3(0, fine * .05, 0));
            if (rnd(r) < print2.sample(smp, float2((p.x + 6) / 12, (2.4 - p.y) / 4.8)).r * .96) { M.ax = M.ay = .45; M.base = mix(float3(.74, .72, .68), ROOM.accent, .18); M.spec = .04; }
        }
        else if (m == PLAQUE)    { M.base = .008; M.spec = .045; M.ax = M.ay = .22; }
        else if (m == GUITAR)
        {
            float3 w = turn(p, -A); float e = smoothstep(.2, 1.25, length(w.xy - float2(ROOM.guitar, -1.5)));
            M.base = mix(ROOM.guitarPaint * 2.2, ROOM.guitarPaint * .25, e); M.spec = .05; M.ax = M.ay = .19;
        }
        else if (m == BULB)
        {
            if (camera || direct) light += through * (VARIANT == 7 ? 5.0 : 9.0) * float3(1, .74, .42) * (.45 + .75 * pow(max(0.0f, -dot(n, d)), 1.5f)); break;
        }
#endif
        else if (m == LED)       { float3 q = p - float3(5.08, KY, 1.64); M.base = LOOK.pilot * .25; M.ax = M.ay = .08; M.emit = LOOK.pilot * (.6 + 5.0 * exp(-dot(q.xy, q.xy) * 900)); }
#ifdef GREY
        else if (m == WALL)      { M.base = float3(.150, .150, .153); M.spec = 0; M.ax = M.ay = .5; }
#endif
        else if (m == FLOOR)
        {   // worn dark boards, they stay put while the amp turns
            float3 p0 = p; p = turn(p0, -A);
            float plank = p.z * .55 + 40, gap = abs(fract(plank) - .5); float id2 = floor(plank);
            float g = fbm(float2(p.x * .55 + id2 * 7, p.z * 9)), sc = fbm(p.xz * float2(.7, 2) + 11);
            M.base = mix(float3(.026, .017, .012), float3(.060, .040, .027), g) * (.65 + .6 * hash1(float2(id2, 3))) * smoothstep(.5, .485, gap);
#if STUDIO
            M.base *= ROOM.floorTint;
#endif
            M.spec = .04; M.ax = M.ay = .16 + .22 * sc; p = p0;
        }
#if STUDIO
        else if (m == WALL)
        {
            float3 w = turn(p, -A); float board = floor(w.x / ROOM.board), tone = hash1(float2(board, 5)), drift = hash1(float2(board, 21)) * 40;
            // growth rings cut lengthwise: long arches, fine pores along them, a knot here and there
            float2 k0 = float2((board + .25 + .5 * tone) * ROOM.board, 7 * hash1(float2(board, 9)) - 2.5), kd = (w.xy - k0) * float2(2.6, .8);
            float around = exp(-dot(kd, kd) * 1.6), ring = w.x * 2.6 + 2.9 * fbm(float2(w.x * 1.1 + drift, w.y * .30)) * ROOM.grain + around * 1.3 + drift;
            float vein = pow(.5 + .5 * sin(ring * 6.2831853), 1.8f), fine = fbm(float2(w.x * 38, w.y * .9 + drift)), cloud = fbm(float2(w.x * 1.3, w.y * .5) + drift);
            M.base = mix(ROOM.woodA, ROOM.woodB, clamp(.10 + .55 * vein + .55 * (cloud - .3), 0.0f, 1.0f)) * (.62 + .60 * fine) * (.55 + .75 * tone) * (1 - .55 * around * smoothstep(.55, 1.0, around));
            M.spec = .035; M.ax = M.ay = .34; n = normalize(n + turn(float3((fine - .5) * .22 * ROOM.grain, 0, 0), A));
        }
#else
        else if (m == WALL)      { float g = fbm(p.xy * .45) ; M.base = float3(.070, .067, .066) * (.55 + .7 * g); M.ax = M.ay = .1; M.spec = 0; }
#endif

        light += through * M.emit;
        float3 X = basisX(n), Y = cross(n, X); float cv = max(.02f, -dot(n, d));
        float3 F = M.spec + (1 - M.spec) * pow(1 - cv, 5.0f) * (1 - .8 * max(M.ax, M.ay));
        float pf = M.metal ? 1.0 : clamp(max(F.x, max(F.y, F.z)) * 1.5f, .1f, .9f);

        const float rough = .5 * (M.ax + M.ay); const bool wide = rough > .15;      // wide highlights: sample the lamps directly, no sparkle
        const float cv0 = max(.02f, -dot(n, d));
        if (! M.metal || wide)
        {
            // softboxes
            float w = rnd(r); int i = w < .60 ? 0 : w < .85 ? 1 : 2; float pick = i == 0 ? .60 : i == 1 ? .25 : .15; Light L = lightAt(i, A);
            float a = rnd(r) * 2 - 1, b = rnd(r) * 2 - 1; float3 lp = L.c + L.u * a + L.v * b, l = lp - p; float q = length(l); l /= q;
            float3 ln = cross(L.u, L.v); float area = 4 * length(ln); ln = normalize(ln); float c = dot(n, l), t2; int m2;
            if (c > 0 && ! march(p + n * .004, l, q, badge, false, A, t2, m2))
            {
                float3 f = M.metal ? float3(0) : M.base / 3.14159;
                if (wide)
                {
                    float3 hv = normalize(l - d); float nh = max(.01f, dot(n, hv)), t2h = (1 - nh * nh) / (nh * nh), a2 = rough * rough, vh = max(.01f, dot(l, hv));
                    float Dd = exp(-t2h / a2) / (3.14159 * a2 * nh * nh * nh * nh), G = min(1.0f, min(2 * nh * cv0 / vh, 2 * nh * c / vh));
                    f += (M.spec + (1 - M.spec) * pow(1 - vh, 5.0f)) * Dd * G / (4 * cv0 * c);
                }
                light += min(through * f * c * L.e * smoothstep(1.0, .75, abs(a)) * smoothstep(1.0, .75, abs(b)) * abs(dot(ln, l)) * area / (q * q * pick), 8.0f);
            }
#if STUDIO && ! defined(GREY)
            {   // the lamps of the room
                int k = min(int(rnd(r) * ROOM.lamps), ROOM.lamps - 1); constant Bulb& B = ROOM.bulb[k];
                float3 bp = turn(B.at + (float3(rnd(r), rnd(r), rnd(r)) - .5) * (B.radius > 0 ? B.radius : 1.2f), A), bl = bp - p; float bq = length(bl); bl /= bq; float bc = dot(n, bl);
                if (bc > 0 && ! march(p + n * .004, bl, bq - B.radius - .02, badge, false, A, t2, m2))
                {
                    float3 f = M.metal ? float3(0) : M.base / 3.14159;
                    if (wide)
                    {
                        float3 hv = normalize(bl - d); float nh = max(.01f, dot(n, hv)), t2h = (1 - nh * nh) / (nh * nh), a2 = rough * rough, vh = max(.01f, dot(bl, hv));
                        float Dd = exp(-t2h / a2) / (3.14159 * a2 * nh * nh * nh * nh), G = min(1.0f, min(2 * nh * cv0 / vh, 2 * nh * bc / vh));
                        f += (M.spec + (1 - M.spec) * pow(1 - vh, 5.0f)) * Dd * G / (4 * cv0 * bc);
                    }
                    light += min(through * f * bc * B.colour * float(ROOM.lamps) / max(bq * bq, .6f), 6.0f);
                }
            }
#endif
            // tube heaters, inside the box only
#if SCENE == 0
            if (p.y > -.3 && p.y < 2.2 && p.z < 1.7 && p.z > -1.5 && abs(p.x) < 5.8)
            {
#if STUDIO
                const float3 T[5] { {0, .92, -.10}, {1.36, .92, -.10}, {2.72, .92, -.10}, {.68, .46, .82}, {2.04, .46, .82} };
#else
                const float3 T[5] { {1.72, .92, -.10}, {2.86, .92, -.10}, {4.00, .92, -.10}, {2.30, .46, .82}, {3.44, .46, .82} };
#endif
                int k = min(int(rnd(r) * 5), 4); float3 tp = T[k]; tp.x *= rnd(r) < .5 ? -1 : 1;
                tp += float3(rnd(r) - .5, (rnd(r) < .5 ? -1 : 1) * (k < 3 ? .86 : .56), rnd(r) - .5) * float3(.10, .5, .10);
                l = tp - p; q = length(l); l /= q; c = dot(n, l);
                if (c > 0 && (! march(p + n * .004, l, q - .06, badge, false, A, t2, m2) || m2 == HEATER))
                    light += through * M.base / 3.14159 * c * LOOK.glow * 14 * P.glow / max(q * q, .04f);
            }
#endif
        }
        camera = false;
        if (rnd(r) < pf)
        {
            float u1 = max(rnd(r), 1e-5f), u2 = rnd(r) * 6.2831853, g = sqrt(-log(u1));
            float3 hv = normalize(n + X * (M.ax * g * cos(u2)) + Y * (M.ay * g * sin(u2))), nd = reflect(d, hv);
            if (dot(nd, n) <= 0) nd = reflect(d, n);
            d = nd; through *= F / pf; direct = true; sampled = wide;
        }
        else
        {
            float a = rnd(r) * 6.2831853, z = rnd(r), s = sqrt(z);
            d = normalize(X * (s * cos(a)) + Y * (s * sin(a)) + n * sqrt(1 - z)); through *= M.base * (1 - F) / (1 - pf); direct = false;
        }
        o = p + n * .003;
        if (bounce > 2) { float q = clamp(max(through.x, max(through.y, through.z)), .05f, 1.0f); if (rnd(r) > q) break; through /= q; }
    }
    light = min(light, P.clampTo); if (any(isnan(light))) light = 0;
    float4 old = acc.read(id); acc.write(P.sample == 0 ? float4(light, 1) : old + float4(light, 1), id);
}
