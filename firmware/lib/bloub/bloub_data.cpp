#include "bloub_data.h"

namespace bloub {

namespace {

// ---------------------------------------------------------------- constants

inline double deg(double d) {
    return (d * kPi) / 180.0;
}

// Measured sphere-face constants (face.ts).
constexpr double kEyeSplit = 15.46;
constexpr double kEyeW = 0.186;
constexpr double kEyeH = 0.412;
constexpr HeadGaze kRestGaze = {28.49, 28.62, -13.0};

// decor.ts
constexpr double kDotX[3] = {-0.557, -0.013, 0.532};
constexpr double kDotR = 0.165;
constexpr double kDotPeak = 1.25;
constexpr int kTearSteps = 96;
constexpr double kTearR1 = 0.118;
constexpr double kTearR2 = 0.012;
constexpr double kTearOffset = 0.172;
constexpr double kBarUprightCy = -0.1875;
constexpr double kTriOrbit = 0.213;
constexpr double kCometDot = 0.129;
constexpr double kNotifAngle = -42.0;
constexpr double kNotifDist = 1.003;
constexpr double kNotifR = 0.15;
constexpr double kNotifPop = 1.14;
constexpr double kNotifMargin = 0.054;

// profiles.ts (measured radial profiles; 64 samples).
constexpr double kProfileEgg[kProfileSamples] = {
    0.8369, 0.8424, 0.8497, 0.8585, 0.8674, 0.8775, 0.8878, 0.8983,
    0.9089, 0.9185, 0.9288, 0.9374, 0.9445, 0.9504, 0.9543, 0.9559,
    0.9555, 0.9519, 0.9466, 0.9389, 0.9302, 0.9193, 0.9085, 0.8969,
    0.8852, 0.8734, 0.8625, 0.8513, 0.8411, 0.8325, 0.8243, 0.8179,
    0.8137, 0.8112, 0.8102, 0.8128, 0.8178, 0.8262, 0.8374, 0.8518,
    0.8702, 0.8922, 0.9169, 0.9446, 0.9741, 1.0023, 1.0267, 1.0433,
    1.0481, 1.0393, 1.0216, 0.9970, 0.9697, 0.9418, 0.9169, 0.8949,
    0.8760, 0.8604, 0.8490, 0.8394, 0.8337, 0.8314, 0.8305, 0.8326};

constexpr double kProfileHexagon[kProfileSamples] = {
    0.9210, 0.9282, 0.9441, 0.9706, 0.9984, 1.0059, 0.9896, 0.9562,
    0.9290, 0.9124, 0.9047, 0.9058, 0.9157, 0.9349, 0.9642, 0.9873,
    0.9882, 0.9665, 0.9336, 0.9105, 0.8968, 0.8918, 0.8955, 0.9080,
    0.9293, 0.9611, 0.9820, 0.9812, 0.9590, 0.9282, 0.9089, 0.8978,
    0.8964, 0.9026, 0.9189, 0.9439, 0.9778, 0.9990, 0.9964, 0.9713,
    0.9439, 0.9274, 0.9196, 0.9206, 0.9308, 0.9502, 0.9799, 1.0121,
    1.0226, 1.0071, 0.9752, 0.9510, 0.9366, 0.9316, 0.9351, 0.9485,
    0.9711, 1.0026, 1.0213, 1.0155, 0.9863, 0.9547, 0.9347, 0.9232};

constexpr double kProfileTriangle[kProfileSamples] = {
    0.7819, 0.8211, 0.8747, 0.9440, 1.0223, 1.0960, 1.1401, 1.1340,
    1.0808, 1.0047, 0.9265, 0.8603, 0.8104, 0.7730, 0.7450, 0.7273,
    0.7151, 0.7118, 0.7148, 0.7245, 0.7427, 0.7680, 0.8037, 0.8518,
    0.9148, 0.9876, 1.0583, 1.1073, 1.1109, 1.0667, 0.9940, 0.9164,
    0.8482, 0.7948, 0.7555, 0.7261, 0.7056, 0.6925, 0.6859, 0.6869,
    0.6938, 0.7084, 0.7305, 0.7615, 0.8040, 0.8595, 0.9311, 1.0092,
    1.0791, 1.1171, 1.1054, 1.0501, 0.9779, 0.9050, 0.8450, 0.7990,
    0.7656, 0.7413, 0.7258, 0.7160, 0.7146, 0.7204, 0.7330, 0.7528};

const StateDef kStateDefs[static_cast<int>(StateId::Count)] = {
    // id, name, duration, minDuration, morph, blinkIn, baseBody, baseFace
    {StateId::Idle, "idle", 2.4, 0.0, 0.45, false, true, true},
    {StateId::Thinking, "thinking", 2.6, 0.0, 0.4, true, false, false},
    {StateId::Wink, "wink", 1.6, 0.0, 0.3, true, true, false},
    {StateId::Wide, "wide", 1.8, 0.0, 0.55, true, true, false},
    {StateId::Alert, "alert", 2.4, 2.0, 0.45, false, false, false},
    {StateId::Notify, "notify", 2.2, 0.0, 0.5, true, true, false},
    {StateId::Exclaim, "exclaim", 2.0, 0.0, 0.45, false, false, false},
    {StateId::Sleep, "sleep", 2.4, 0.0, 0.5, false, false, false},
    {StateId::Egg, "egg", 1.8, 0.0, 0.4, true, false, false},
    {StateId::Hexagon, "hexagon", 1.6, 0.0, 0.4, true, false, false},
    {StateId::Play, "play", 2.0, 0.0, 0.5, true, false, false},
    {StateId::Orbit, "orbit", 3.4, 2.5, 0.6, false, false, false},
    {StateId::Burst, "burst", 2.6, 2.4, 0.4, false, false, false},
    {StateId::Comet, "comet", 2.4, 2.4, 0.45, false, false, false},
    {StateId::Swirl, "swirl", 1.3, 1.3, 0.3, true, true, true},
};

const double kPoseSeconds[static_cast<int>(StateId::Count)] = {
    1.0,   // idle
    1.1,   // thinking
    0.8,   // wink
    0.8,   // wide
    0.75,  // alert
    0.9,   // notify
    0.8,   // exclaim
    0.45,  // sleep
    0.8,   // egg
    0.8,   // hexagon
    0.9,   // play
    1.2,   // orbit
    0.45,  // burst
    1.15,  // comet
    0.5,   // swirl
};

const StateId kSequence[14] = {
    StateId::Idle, StateId::Thinking, StateId::Wink, StateId::Wide,
    StateId::Alert, StateId::Notify, StateId::Exclaim, StateId::Sleep,
    StateId::Egg, StateId::Hexagon, StateId::Play, StateId::Orbit,
    StateId::Burst, StateId::Comet};

// expressions.ts order and values.
const BotExpression kExpressions[static_cast<int>(ExpressionId::Count)] = {
    {ExpressionId::Neutre, {28.49, 28.62, -13.0}, 15.46,
     {{0.186, 0.412, 1.0, 0.0}, {0.186, 0.412, 1.0, 0.0}}},
    {ExpressionId::Attentif, {4.0, 5.0, -4.0}, 16.0,
     {{0.21, 0.44, 1.0, 0.0}, {0.21, 0.44, 1.0, 0.0}}},
    {ExpressionId::Surpris, {3.0, -3.0, 0.0}, 19.0,
     {{0.45, 0.47, 1.0, 0.0}, {0.45, 0.47, 1.0, 0.0}}},
    {ExpressionId::Excite, {6.0, -14.0, 0.0}, 19.5,
     {{0.4, 0.56, 1.0, -10.0}, {0.4, 0.56, 1.0, 10.0}}},
    {ExpressionId::Heureux, {5.0, 9.0, 0.0}, 17.0,
     {{0.27, 0.17, 1.0, 14.0}, {0.27, 0.17, 1.0, -14.0}}},
    {ExpressionId::Hilare, {4.0, 14.0, 0.0}, 18.0,
     {{0.34, 0.13, 1.0, 20.0}, {0.34, 0.13, 1.0, -20.0}}},
    {ExpressionId::Colere, {3.0, 7.0, 0.0}, 17.0,
     {{0.34, 0.15, 1.0, 30.0}, {0.34, 0.15, 1.0, -30.0}}},
    {ExpressionId::Triste, {3.0, -13.0, 0.0}, 16.0,
     {{0.22, 0.4, 1.0, -28.0}, {0.22, 0.4, 1.0, 28.0}}},
    {ExpressionId::Effraye, {2.0, -20.0, 0.0}, 20.5,
     {{0.4, 0.6, 1.0, 0.0}, {0.4, 0.6, 1.0, 0.0}}},
    {ExpressionId::Mefiant, {12.0, 6.0, -6.0}, 16.0,
     {{0.21, 0.4, 1.0, 0.0}, {0.22, 0.15, 1.0, 0.0}}},
    {ExpressionId::Confus, {-14.0, 3.0, 8.0}, 16.5,
     {{0.2, 0.44, 1.0, -18.0}, {0.28, 0.17, 1.0, 14.0}}},
    {ExpressionId::Curieux, {16.0, -9.0, -15.0}, 16.5,
     {{0.24, 0.46, 1.0, -8.0}, {0.2, 0.38, 1.0, -8.0}}},
    {ExpressionId::Fier, {5.0, 17.0, 0.0}, 17.0,
     {{0.3, 0.15, 1.0, 18.0}, {0.3, 0.15, 1.0, -18.0}}},
    {ExpressionId::Timide, {-19.0, -14.0, -7.0}, 14.0,
     {{0.17, 0.3, 1.0, 0.0}, {0.17, 0.3, 1.0, 0.0}}},
    {ExpressionId::Blase, {-22.0, 2.0, 0.0}, 16.0,
     {{0.3, 0.12, 1.0, 0.0}, {0.3, 0.12, 1.0, 0.0}}},
    {ExpressionId::Somnolent, {6.0, -9.0, -3.0}, 16.0,
     {{0.2, 0.42, 0.42, 0.0}, {0.2, 0.42, 0.42, 0.0}}},
};

const char* const kExpressionNames[static_cast<int>(ExpressionId::Count)] = {
    "neutre", "attentif", "surpris", "excite", "heureux", "hilare",
    "colere", "triste", "effraye", "mefiant", "confus", "curieux",
    "fier", "timide", "blase", "somnolent"};

// English aliases for Bloub's expression names, so the serial console and
// simulator accept familiar spellings while staying compatible with Bloub's
// catalogue IDs.
struct ExpressionAlias {
    const char* english;
    ExpressionId id;
};

constexpr ExpressionAlias kExpressionAliases[static_cast<int>(ExpressionId::Count)] = {
    {"neutral",     ExpressionId::Neutre},
    {"attentive",   ExpressionId::Attentif},
    {"surprised",   ExpressionId::Surpris},
    {"excited",     ExpressionId::Excite},
    {"happy",       ExpressionId::Heureux},
    {"hilarious",   ExpressionId::Hilare},
    {"angry",       ExpressionId::Colere},
    {"sad",         ExpressionId::Triste},
    {"afraid",      ExpressionId::Effraye},
    {"suspicious",  ExpressionId::Mefiant},
    {"confused",    ExpressionId::Confus},
    {"curious",     ExpressionId::Curieux},
    {"proud",       ExpressionId::Fier},
    {"shy",         ExpressionId::Timide},
    {"bored",       ExpressionId::Blase},
    {"sleepy",      ExpressionId::Somnolent},
};

bool asciiEqualsIgnoreCase(const char* a, const char* b) {
    if (!a || !b) return false;
    while (*a && *b) {
        char ca = *a++;
        char cb = *b++;
        if (ca >= 'A' && ca <= 'Z') ca = static_cast<char>(ca - 'A' + 'a');
        if (cb >= 'A' && cb <= 'Z') cb = static_cast<char>(cb - 'A' + 'a');
        if (ca != cb) return false;
    }
    return *a == 0 && *b == 0;
}

// ------------------------------------------------------------- shape helpers

// Convex hull of two circles, matching shape.ts hullOfCircles().
int hullOfCircles(double x1, double y1, double r1, double x2, double y2, double r2v,
                  Point* out, int maxOut) {
    const double dx = x2 - x1;
    const double dy = y2 - y1;
    double dist = bsqrt(dx * dx + dy * dy);
    if (dist == 0.0) dist = 1e-6;
    const double base = batan2(dy, dx);
    const double spread = bacos(clamp((r1 - r2v) / dist, -1.0, 1.0));
    const int half = kTearSteps / 2;  // 48
    int n = 0;
    for (int i = 0; i <= half && n < maxOut; ++i) {
        const double a = base + spread + ((kTau - 2.0 * spread) * static_cast<double>(i)) / static_cast<double>(half);
        out[n].x = x1 + bcos(a) * r1;
        out[n].y = y1 + bsin(a) * r1;
        ++n;
    }
    for (int i = 0; i <= half && n < maxOut; ++i) {
        const double a = base - spread + ((2.0 * spread) * static_cast<double>(i)) / static_cast<double>(half);
        out[n].x = x2 + bcos(a) * r2v;
        out[n].y = y2 + bsin(a) * r2v;
        ++n;
    }
    return n;
}

// Polygon -> radial profile by ray casting from (cx, cy), matching profileFromPolygon().
void profileFromPolygon(const Point* poly, int n, double cx, double cy, double* radii) {
    for (int k = 0; k < kProfileSamples; ++k) {
        const double angle = (static_cast<double>(k) / static_cast<double>(kProfileSamples)) * kTau;
        const double dx = bcos(angle);
        const double dy = bsin(angle);
        double best = 0.0;
        for (int i = 0; i < n; ++i) {
            const Point& a = poly[i];
            const Point& b = poly[(i + 1) % n];
            const double ex = b.x - a.x;
            const double ey = b.y - a.y;
            const double den = dx * ey - dy * ex;
            if (bfabs(den) < 1e-9) continue;
            const double px = a.x - cx;
            const double py = a.y - cy;
            const double t = (px * ey - py * ex) / den;
            const double u = (px * dy - py * dx) / den;
            if (t > best && u >= 0.0 && u <= 1.0) best = t;
        }
        radii[k] = best;
    }
}

struct Tables {
    bool ready;
    double barUpright[kProfileSamples];
    double barItalic[kProfileSamples];
    Point tear[110];
    int tearCount;
    ArcSeed rings[6];
    ArcSeed swoosh[4];
    ArcSeed comet[4];

    struct ParticleSeed {
        double birth;
        double angle;
        double rho;
    };
    ParticleSeed particles[5];

    double blinks[kMaxBlinks];
    int blinkCount;

    CycleBlock cycle[14];
    int cycleCount;
    double cycleTotal;
};

Tables g_tables = {};

void initTables() {
    if (g_tables.ready) return;

    // Non-radial upright "!" bar: hull of a large top circle and a small bottom
    // circle, converted to a radial profile around its visual centre.
    Point poly[110];
    int n = hullOfCircles(0.0, -0.505, 0.132, 0.0, 0.13, 0.075, poly, 110);
    profileFromPolygon(poly, n, 0.0, kBarUprightCy, g_tables.barUpright);

    // Italic "!" bar: pure capsule of width 0.269 and length 0.776.
    n = hullOfCircles(0.0, -0.2535, 0.1345, 0.0, 0.2535, 0.1345, poly, 110);
    profileFromPolygon(poly, n, 0.0, 0.0, g_tables.barItalic);

    // Italic "!" dot: teardrop path. polyPath() rounds every coordinate with r2().
    n = hullOfCircles(0.0, 0.0, kTearR1, 0.0, kTearOffset, kTearR2, poly, 110);
    g_tables.tearCount = n;
    for (int i = 0; i < n; ++i) {
        g_tables.tear[i].x = r2(poly[i].x);
        g_tables.tear[i].y = r2(poly[i].y);
    }

    // RINGS: RNG consumed in object-literal property order.
    {
        Rng rng(0xa11ce);
        for (int i = 0; i < 6; ++i) {
            ArcSeed& s = g_tables.rings[i];
            s.a = 1.3 + rng.next() * 0.1;
            s.k = 0.05 + rng.next() * 0.4;
            s.tilt = (static_cast<double>(i) / 6.0) * kPi + rng.next() * 0.5;
            s.speed = 3.0 + rng.next() * 0.7;
            s.phase = rng.next() * kTau;
            s.sweep = 0.6 + rng.next() * 0.25;
            s.hue = (static_cast<double>(i) * 360.0) / 6.0 + rng.next() * 30.0;
            s.hueSpan = 60.0 + rng.next() * 60.0;
            s.width = 0.05 + rng.next() * 0.012;
            s.cx = 0.0;
            s.cy = 0.1;
        }
    }

    // SWOOSH: deterministic table.
    for (int i = 0; i < 4; ++i) {
        ArcSeed& s = g_tables.swoosh[i];
        const double di = static_cast<double>(i);
        s.a = 0.78 + di * 0.2;
        s.k = 0.05 + di * 0.02;
        s.tilt = -0.62 + di * 0.05;
        s.speed = 0.3;
        s.phase = 0.06 * di;
        s.sweep = 0.4;
        s.hue = 95.0 + di * 62.0;
        s.hueSpan = 100.0;
        s.width = 0.05;
        s.cx = 0.0;
        s.cy = -0.12;
    }

    // COMET_RIBBONS.
    {
        Rng rng(0xc0e7);
        for (int i = 0; i < 4; ++i) {
            const double d = static_cast<double>(i) - 1.5;
            ArcSeed& s = g_tables.comet[i];
            s.a = 0.85 * (1.0 + d * 0.03);
            s.k = (0.15 / 0.85) * (1.0 + d * 0.16);
            s.tilt = (34.0 * kPi) / 180.0 + d * 0.035;
            s.speed = 210.0 / 360.0;
            s.phase = -static_cast<double>(i) * 0.045 + rng.next() * 0.012;
            s.sweep = 0.34;
            s.hue = static_cast<double>(i) * 85.0 + rng.next() * 20.0;
            s.hueSpan = 80.0;
            s.width = 0.095;
            s.cx = 0.0;
            s.cy = 0.0;
        }
    }

    // Burst particle seeds.
    {
        Rng rng(0xbeef);
        for (int i = 0; i < 5; ++i) {
            g_tables.particles[i].birth = static_cast<double>(i) * 0.2;
            g_tables.particles[i].angle = rng.next() * kTau;
            g_tables.particles[i].rho = 0.58 + rng.next() * 0.18;
        }
    }

    // Deterministic blink schedule: same RNG call order as face.ts.
    {
        Rng rng(0x5eed);
        double t = 1.4;
        int count = 0;
        while (t < 900.0 && count < kMaxBlinks) {
            g_tables.blinks[count++] = t;
            t += 1.9 + rng.next() * 2.7;
            if (rng.next() < 0.18 && count < kMaxBlinks) {
                g_tables.blinks[count++] = t;
                t += 0.24;
            }
        }
        g_tables.blinkCount = count;
    }

    // Default measured cycle: SEQUENCE with Bloub's clampDuration().
    {
        int count = 0;
        double total = 0.0;
        for (int i = 0; i < 14; ++i) {
            const StateId id = kSequence[i];
            const double duration = clampDuration(id, stateDef(id).duration);
            g_tables.cycle[count].state = id;
            g_tables.cycle[count].duration = duration;
            total += duration;
            ++count;
        }
        g_tables.cycleCount = count;
        g_tables.cycleTotal = total;
    }

    g_tables.ready = true;
}

void makeCircle(double radius, Silhouette& sil, double cx = 0.0, double cy = 0.0) {
    for (int i = 0; i < kProfileSamples; ++i) sil.radii[i] = radius;
    sil.rot = 0.0;
    sil.cx = cx;
    sil.cy = cy;
    sil.sx = 1.0;
    sil.sy = 1.0;
}

void makeProfile(const double* profile, Silhouette& sil, double rot = 0.0,
                 double cx = 0.0, double cy = 0.0) {
    for (int i = 0; i < kProfileSamples; ++i) sil.radii[i] = profile[i];
    sil.rot = rot;
    sil.cx = cx;
    sil.cy = cy;
    sil.sx = 1.0;
    sil.sy = 1.0;
}

void makeSpinningTriangle(double rot, Silhouette& sil) {
    makeProfile(kProfileTriangle, sil, rot, -kTriOrbit * bsin(rot), kTriOrbit * bcos(rot));
}

void basePose(Pose& p) {
    makeCircle(1.0, p.sil);
    p.offX = 0.0;
    p.offY = 0.0;
    p.gaze = kRestGaze;
    p.split = kEyeSplit;
    p.eyes[0] = {kEyeW, kEyeH, 1.0, 0.0};
    p.eyes[1] = {kEyeW, kEyeH, 1.0, 0.0};
    p.eyeAlpha = 1.0;
    p.bodyAlpha = 1.0;
    p.dotCount = 0;
    p.arcCount = 0;
    p.hasNotif = false;
    p.notifX = 0.0;
    p.notifY = 0.0;
    p.notifR = 0.0;
    p.notifNotch = 0.0;
    p.dotsBehind = false;
}

void pairEyeCfg(double w, double h, double tilt, double open, EyeCfg out[2]) {
    out[0] = {w, h, open, tilt};
    out[1] = {w, h, open, -tilt};
}

void addCircleDot(Pose& p, double x, double y, double r, double opacity,
                  bool hasDepth = false, double depth = 0.0) {
    if (p.dotCount >= kMaxDots) return;
    DotRender& d = p.dots[p.dotCount++];
    d.x = x;
    d.y = y;
    d.r = r;
    d.opacity = opacity;
    d.shape = DotShape::Circle;
    d.rot = 0.0;
    d.hasDepth = hasDepth;
    d.depth = depth;
}

void addTearDot(Pose& p, double x, double y, double r, double opacity, double rotDeg) {
    if (p.dotCount >= kMaxDots) return;
    DotRender& d = p.dots[p.dotCount++];
    d.x = x;
    d.y = y;
    d.r = r;
    d.opacity = opacity;
    d.shape = DotShape::Tear;
    d.rot = rotDeg;
    d.hasDepth = false;
    d.depth = 0.0;
}

void addArcSpec(Pose& p, const ArcSeed& seed, double t, double opacity) {
    if (p.arcCount >= kMaxArcs) return;
    ArcSpec& a = p.arcs[p.arcCount++];
    a.seed = seed;
    a.t = t;
    a.opacity = opacity;
}

double dotPulse(double t, int index) {
    const double x = (t - static_cast<double>(index) * 0.5) / 1.5;
    const double p = frac(frac(x) + 1.0);
    const double k = p < 0.5 ? 0.5 - 0.5 * bcos(p * kTau) : 0.0;
    return clamp(k * 2.0);
}

double blinkLid(double t) {
    // Same schedule and scan as face.ts: blinks stop after 900 s, they are not
    // wrapped (a wrap would add periodic blinks Bloub never shows).
    const int count = g_tables.blinkCount;
    for (int i = 0; i < count; ++i) {
        const double start = g_tables.blinks[i];
        if (t < start) break;
        const double k = (t - start) / 0.18;
        if (k >= 0.0 && k <= 1.0) {
            return k < 0.45 ? 1.0 - k / 0.45 : (k - 0.45) / 0.55;
        }
    }
    return 1.0;
}

void spinVec3(const double u[3], const double v[3], double angle, double outU[3], double outV[3]) {
    const double c = bcos(angle);
    const double s = bsin(angle);
    outU[0] = u[0] * c + v[0] * s;
    outU[1] = u[1] * c + v[1] * s;
    outU[2] = u[2] * c + v[2] * s;
    outV[0] = v[0] * c - u[0] * s;
    outV[1] = v[1] * c - u[1] * s;
    outV[2] = v[2] * c - u[2] * s;
}

}  // namespace

// --------------------------------------------------------------- accessors

const StateDef& stateDef(StateId id) {
    const int idx = static_cast<int>(id);
    if (idx < 0 || idx >= static_cast<int>(StateId::Count)) return kStateDefs[0];
    return kStateDefs[idx];
}

int stateIndex(StateId id) {
    return static_cast<int>(id);
}

const char* stateName(StateId id) {
    return stateDef(id).name;
}

bool stateIdFromName(const char* name, StateId& out) {
    for (int i = 0; i < static_cast<int>(StateId::Count); ++i) {
        if (asciiEqualsIgnoreCase(name, kStateDefs[i].name)) {
            out = kStateDefs[i].id;
            return true;
        }
    }
    return false;
}

const BotExpression& expression(ExpressionId id) {
    const int idx = static_cast<int>(id);
    if (idx < 0 || idx >= static_cast<int>(ExpressionId::Count)) {
        return kExpressions[0];
    }
    return kExpressions[idx];
}

const char* expressionName(ExpressionId id) {
    const int idx = static_cast<int>(id);
    if (idx < 0 || idx >= static_cast<int>(ExpressionId::Count)) {
        return kExpressionNames[0];
    }
    return kExpressionNames[idx];
}

bool expressionIdFromName(const char* name, ExpressionId& out) {
    for (int i = 0; i < static_cast<int>(ExpressionId::Count); ++i) {
        if (asciiEqualsIgnoreCase(name, kExpressionNames[i])) {
            out = static_cast<ExpressionId>(i);
            return true;
        }
    }
    // Fall back to English aliases.
    for (int i = 0; i < static_cast<int>(ExpressionId::Count); ++i) {
        if (asciiEqualsIgnoreCase(name, kExpressionAliases[i].english)) {
            out = kExpressionAliases[i].id;
            return true;
        }
    }
    return false;
}

double statePoseSeconds(StateId id) {
    const int idx = static_cast<int>(id);
    if (idx < 0 || idx >= static_cast<int>(StateId::Count)) return 0.0;
    return kPoseSeconds[idx];
}

const StateId* sequenceOrder() {
    return kSequence;
}

int sequenceCount() {
    return 14;
}

double radiusAtAngle(const double* radii, double angle) {
    const int n = kProfileSamples;
    const double t = wrap(angle / kTau, 1.0) * static_cast<double>(n);
    const int i = static_cast<int>(bfloor(t));
    const int i0 = ((i % n) + n) % n;
    const int i1 = (i0 + 1) % n;
    return lerp(radii[i0], radii[i1], t - static_cast<double>(i));
}

double blinkScale(double lid) {
    return 0.06 + 0.94 * clamp(lid);
}

void eyePoses(const HeadGaze& gaze, double scale, double split, EyePose3 out[2]) {
    double f[3] = {0.0, 0.0, 1.0};
    double right[3] = {1.0, 0.0, 0.0};
    double down[3] = {0.0, 1.0, 0.0};
    double u[3];
    double v[3];

    spinVec3(f, right, deg(gaze.yaw), u, v);
    for (int i = 0; i < 3; ++i) { f[i] = u[i]; right[i] = v[i]; }

    spinVec3(down, f, deg(gaze.pitch), u, v);
    for (int i = 0; i < 3; ++i) { down[i] = u[i]; f[i] = v[i]; }

    spinVec3(right, down, deg(gaze.roll), u, v);
    for (int i = 0; i < 3; ++i) { right[i] = u[i]; down[i] = v[i]; }

    for (int k = 0; k < 2; ++k) {
        const double side = (k == 0) ? -1.0 : 1.0;
        double ef[3];
        double er[3];
        spinVec3(f, right, deg(split * side), ef, er);
        EyePose3& e = out[k];
        e.x = ef[0] * scale;
        e.y = ef[1] * scale;
        e.a = er[0];
        e.b = er[1];
        e.c = down[0];
        e.d = down[1];
        e.depth = ef[2];
    }
}

void liveliness(double t, double wander, bool blink, Liveliness& out) {
    out.dYaw = (loopNoise(t, 11.3, 0.4) * 5.5 + loopNoise(t, 3.7, 2.1) * 1.6) * wander;
    out.dPitch = (loopNoise(t, 9.1, 1.3) * 4.2 + loopNoise(t, 4.3, 0.7) * 1.3) * wander;
    out.dRoll = loopNoise(t, 13.7, 3.2) * 2.2 * wander;
    out.lid = blink ? blinkLid(t) : 1.0;
    out.driftX = loopNoise(t, 7.9, 1.9) * 0.006;
    out.driftY = loopNoise(t, 5.3, 0.3) * 0.007;
    out.breath = 1.0 + bsin((t / 3.4) * kPi * 2.0) * 0.005;
}

// ------------------------------------------------------------------- poses

void statePose(StateId id, double t, Pose& p) {
    initTables();
    basePose(p);

    switch (id) {
        case StateId::Idle: {
            break;
        }

        case StateId::Thinking: {
            const double mid = dotPulse(t, 1);
            const double emerge = 0.3 + 0.7 * easeOutCubic(clamp(t / 0.3));
            makeCircle(kDotR * (1.0 + (kDotPeak - 1.0) * mid), p.sil, kDotX[1]);
            p.eyeAlpha = 0.0;
            for (int j = 0; j < 2; ++j) {
                const int i = j == 0 ? 0 : 2;
                const double k = dotPulse(t, i);
                addCircleDot(p, kDotX[i] * emerge, 0.0,
                             kDotR * (1.0 + (kDotPeak - 1.0) * k), 0.55 + 0.45 * k);
            }
            break;
        }

        case StateId::Wink: {
            p.gaze = {-5.37, 4.55, 6.7};
            p.split = 16.25;
            p.eyes[0] = {0.236, 0.464, 1.0, 0.0};
            p.eyes[1] = {0.447, 0.089, 1.0, 0.0};
            break;
        }

        case StateId::Wide: {
            p.gaze = {6.92, -21.96, 11.6};
            p.split = 18.43;
            pairEyeCfg(0.356, 0.875, 0.0, 1.0, p.eyes);
            break;
        }

        case StateId::Alert: {
            const double prog = clamp(t / 1.5);
            const double travel = easeInOutCubic(prog) * 0.82 - 0.087;
            const double back = t > 1.6 ? clamp((t - 1.6) / 0.4) : 0.0;
            const double x = travel * (1.0 - back) + 0.1 * back;
            const double buzz = bsin(t * 2.5 * kTau) * 0.005;
            const double tilt = (17.7 * kPi) / 180.0;
            makeProfile(g_tables.barItalic, p.sil, tilt, x, -0.325 - buzz);
            p.eyeAlpha = 0.0;
            addTearDot(p, x - bsin(tilt) * 0.58, -0.325 + bcos(tilt) * 0.58 + buzz * 2.8,
                       0.118, 1.0, (tilt * 180.0) / kPi);
            break;
        }

        case StateId::Notify: {
            const double prog = clamp(t / 0.45);
            const double pop = 1.0 + (kNotifPop - 1.0) * bsin(prog * kPi) * (1.0 - prog * 0.35);
            const double r = kNotifR * (prog < 1.0 ? pop : 1.0);
            const double a = (kNotifAngle * kPi) / 180.0;
            p.gaze = {-21.94, -5.82, -12.2};
            p.split = 18.89;
            pairEyeCfg(0.505, 0.498, 0.0, 1.0, p.eyes);
            p.hasNotif = true;
            p.notifX = bcos(a) * kNotifDist;
            p.notifY = bsin(a) * kNotifDist;
            p.notifR = r;
            p.notifNotch = r + kNotifMargin;
            break;
        }

        case StateId::Exclaim: {
            makeProfile(g_tables.barUpright, p.sil, 0.0, 0.0, kBarUprightCy);
            p.eyeAlpha = 0.0;
            addCircleDot(p, -0.012, 0.526, 0.113, 1.0);
            break;
        }

        case StateId::Sleep: {
            makeCircle(0.1585, p.sil, 0.0, 0.11 + bsin(t * (kTau / 0.6)) * 0.19);
            p.eyeAlpha = 0.0;
            break;
        }

        case StateId::Egg: {
            makeProfile(kProfileEgg, p.sil);
            p.gaze = {19.97, 26.01, -17.1};
            p.split = 11.07;
            pairEyeCfg(0.164, 0.385, 0.0, 1.0, p.eyes);
            break;
        }

        case StateId::Hexagon: {
            makeProfile(kProfileHexagon, p.sil);
            p.gaze = {23.11, 24.42, -13.3};
            p.split = 13.37;
            pairEyeCfg(0.177, 0.411, 0.0, 1.0, p.eyes);
            break;
        }

        case StateId::Play: {
            const double fade = clamp(t / 0.35) * clamp((2.2 - t) / 0.5);
            makeSpinningTriangle(0.0, p.sil);
            p.gaze = {12.0, -8.0, -6.0};
            p.split = 15.0;
            pairEyeCfg(0.18, 0.34, 0.0, 1.0, p.eyes);
            for (int i = 0; i < 4; ++i) {
                ArcSeed seed = g_tables.swoosh[i];
                seed.cx = 0.45 - t * 0.42;
                addArcSpec(p, seed, t, fade);
            }
            break;
        }

        case StateId::Orbit: {
            const double ramp = easeInOutCubic(clamp(t / 0.35));
            const double rot = -kTau * 1.25 * t * ramp;
            const double back = easeInOutCubic(clamp((t - 1.6) / 0.9));
            Silhouette tri;
            makeSpinningTriangle(rot, tri);
            p.sil.rot = rot;
            for (int i = 0; i < kProfileSamples; ++i) {
                p.sil.radii[i] = tri.radii[i] + (1.0 - tri.radii[i]) * back;
            }
            p.sil.cx = tri.cx * (1.0 - back);
            p.sil.cy = tri.cy * (1.0 - back);
            p.sil.sx = 1.0;
            p.sil.sy = 1.0;
            const double fade = clamp(t / 0.8) * clamp((3.6 - t) / 0.9);
            p.gaze.yaw = kRestGaze.yaw + bsin(t * 6.5) * 65.0 * (1.0 - back);
            p.gaze.pitch = -4.0 + back * 32.0;
            p.gaze.roll = -13.0;
            pairEyeCfg(0.18, 0.34 + back * 0.07, 0.0, 1.0, p.eyes);
            for (int i = 0; i < 6; ++i) {
                addArcSpec(p, g_tables.rings[i], t,
                           fade * clamp((t - static_cast<double>(i) * 0.13) / 0.3));
            }
            break;
        }

        case StateId::Burst: {
            const double collapse = 1.0 - 0.834 * easeOutQuint(clamp(t / 0.7));
            const double regrow = easeOutQuint(clamp((t - 1.7) / 0.7));
            makeCircle(collapse + (1.0 - collapse) * regrow, p.sil);
            p.eyeAlpha = clamp((t - 1.85) / 0.4);
            DotRender dots[5];
            const int n = particles(t, dots);
            for (int i = 0; i < n; ++i) {
                if (p.dotCount < kMaxDots) p.dots[p.dotCount++] = dots[i];
            }
            p.dotsBehind = true;
            break;
        }

        case StateId::Comet: {
            const double collapse = 1.0 - (1.0 - kCometDot) * easeOutQuint(clamp(t / 0.55));
            const double regrow = easeOutQuint(clamp((t - 1.85) / 0.6));
            const double fade = clamp((t - 0.15) / 0.25) * clamp((1.95 - t) / 0.3);
            makeCircle(collapse + (1.0 - collapse) * regrow, p.sil, 0.0,
                       bsin(clamp(t / 1.7) * kPi) * 0.035);
            p.eyeAlpha = clamp((t - 2.0) / 0.35);
            for (int i = 0; i < 4; ++i) {
                addArcSpec(p, g_tables.comet[i], t, fade);
            }
            break;
        }

        case StateId::Swirl: {
            for (int i = 0; i < 3; ++i) {
                const double opacity =
                    clamp((t - static_cast<double>(i) * 0.06) / 0.14) *
                    clamp((1.22 - t) / 0.34);
                addArcSpec(p, g_tables.rings[i], t, opacity);
            }
            break;
        }

        case StateId::Count:
        default:
            break;
    }
}

// --------------------------------------------------------------- decor API

const ArcSeed* ringSeeds() {
    initTables();
    return g_tables.rings;
}

int ringSeedCount() {
    return 6;
}

const ArcSeed* swooshSeeds() {
    initTables();
    return g_tables.swoosh;
}

int swooshSeedCount() {
    return 4;
}

const ArcSeed* cometRibbonSeeds() {
    initTables();
    return g_tables.comet;
}

int cometRibbonSeedCount() {
    return 4;
}

const Point* tearPolygon() {
    initTables();
    return g_tables.tear;
}

int tearPolygonCount() {
    initTables();
    return g_tables.tearCount;
}

int particles(double t, DotRender out[5]) {
    initTables();
    int count = 0;
    for (int i = 0; i < 5; ++i) {
        const auto& p = g_tables.particles[i];
        const double u = t - p.birth;
        if (u < 0.0 || u > 0.62) continue;
        const double rho = p.rho * bpow(0.75, u * 10.0);
        const double a = p.angle + (u * 100.0 * kPi) / 180.0;
        DotRender& d = out[count++];
        d.x = bcos(a) * rho;
        d.y = bsin(a) * rho;
        d.r = 0.04 + 0.028 * clamp(u / 0.55);
        d.opacity = clamp(u / 0.06) * clamp((0.62 - u) / 0.08);
        d.shape = DotShape::Circle;
        d.rot = 0.0;
        d.hasDepth = true;
        d.depth = clamp(1.0 - rho / 0.8);
    }
    return count;
}

void arcRender(const ArcSeed& seed, double t, double scale, double opacity, ArcRender& out) {
    const double spin = seed.phase + t * seed.speed * kTau;
    const double cu = bcos(seed.tilt);
    const double su = bsin(seed.tilt);
    const double kz = bsqrt(clamp(1.0 - seed.k * seed.k, 0.0, 1.0));
    const double span = seed.sweep * kTau;
    const int N = kArcSamples;
    for (int i = 0; i <= N; ++i) {
        const double th = spin + (static_cast<double>(i) / static_cast<double>(N)) * span;
        const double ct = bcos(th);
        const double st = bsin(th);
        const double x = seed.a * (ct * cu + st * -su * seed.k) + seed.cx;
        const double y = seed.a * (ct * su + st * cu * seed.k) + seed.cy;
        const double z = seed.a * st * kz;
        out.points[i].x = r2(x * scale);
        out.points[i].y = r2(y * scale);
        out.side[i] = z < 0.0 ? 1 : 0;
    }
    out.count = N + 1;
    out.width = seed.width * scale;
    out.opacity = opacity;
}

// ----------------------------------------------------------------- cycles

double minDurationOf(StateId state) {
    const StateDef& d = stateDef(state);
    const double measured = d.minDuration > 0.0 ? d.minDuration : kMinBlock;
    return measured > kMinBlock ? measured : kMinBlock;
}

double clampDuration(StateId state, double seconds) {
    const double snapped = jsRound(seconds / 0.1) * 0.1;
    double bounded = snapped;
    const double lo = minDurationOf(state);
    if (bounded < lo) bounded = lo;
    if (bounded > 10.0) bounded = 10.0;
    return r2(bounded);
}

const CycleBlock* defaultCycleBlocks() {
    initTables();
    return g_tables.cycle;
}

int defaultCycleCount() {
    initTables();
    return g_tables.cycleCount;
}

double totalDuration(const CycleBlock* blocks, int count) {
    double sum = 0.0;
    for (int i = 0; i < count; ++i) sum += blocks[i].duration;
    return sum;
}

double offsetOf(const CycleBlock* blocks, int count, int index) {
    double acc = 0.0;
    for (int i = 0; i < index && i < count; ++i) acc += blocks[i].duration;
    return acc;
}

void blockAt(const CycleBlock* blocks, int count, double t, int& index, double& elapsed) {
    const double total = totalDuration(blocks, count);
    if (count <= 0 || total <= 0.0) {
        index = 0;
        elapsed = 0.0;
        return;
    }
    const double wrapped = (t >= 0.0 && t < total) ? t : wrap(t, total);
    double acc = 0.0;
    for (int i = 0; i < count; ++i) {
        const double end = acc + blocks[i].duration;
        if (wrapped < end) {
            index = i;
            elapsed = wrapped - acc;
            return;
        }
        acc = end;
    }
    index = count - 1;
    elapsed = 0.0;
}

}  // namespace bloub
