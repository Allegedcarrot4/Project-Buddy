#include "bloub_engine.h"

namespace bloub {

namespace {

inline double max0(double v) {
    return v < 0.0 ? 0.0 : v;
}

BotExpression blendExpression(const BotExpression& a, const BotExpression& b, double t) {
    BotExpression out;
    out.id = b.id;
    out.gaze.yaw = lerp(a.gaze.yaw, b.gaze.yaw, t);
    out.gaze.pitch = lerp(a.gaze.pitch, b.gaze.pitch, t);
    out.gaze.roll = lerp(a.gaze.roll, b.gaze.roll, t);
    out.split = lerp(a.split, b.split, t);
    for (int i = 0; i < 2; ++i) {
        out.eyes[i].w = lerp(a.eyes[i].w, b.eyes[i].w, t);
        out.eyes[i].h = lerp(a.eyes[i].h, b.eyes[i].h, t);
        out.eyes[i].open = lerp(a.eyes[i].open, b.eyes[i].open, t);
        out.eyes[i].tilt = lerp(a.eyes[i].tilt, b.eyes[i].tilt, t);
    }
    return out;
}

void blendSilhouette(const Silhouette& a, const Silhouette& b, double t, Silhouette& out) {
    for (int i = 0; i < kProfileSamples; ++i) {
        out.radii[i] = lerp(a.radii[i], b.radii[i], t);
    }
    double dRot = b.rot - a.rot;
    // Same shortest-arc normalisation as shape.ts blend()'s two while loops
    // (result in [-pi, pi], with +odd*pi and -odd*pi keeping their signs).
    while (dRot > kPi) dRot -= kTau;
    while (dRot < -kPi) dRot += kTau;
    out.rot = a.rot + dRot * t;
    out.cx = lerp(a.cx, b.cx, t);
    out.cy = lerp(a.cy, b.cy, t);
    out.sx = lerp(a.sx, b.sx, t);
    out.sy = lerp(a.sy, b.sy, t);
}

inline void lerpEyeCfg(const EyeCfg& a, const EyeCfg& b, double t, EyeCfg& out) {
    out.w = lerp(a.w, b.w, t);
    out.h = lerp(a.h, b.h, t);
    out.open = lerp(a.open, b.open, t);
    out.tilt = lerp(a.tilt, b.tilt, t);
}

bool copyDot(const DotRender& src, DotRender& dst) {
    if (src.opacity <= kFrameAlphaFilter) return false;
    if (src.r <= kFrameDotRadiusFilter) return false;
    dst = src;
    return true;
}

bool copyArc(const ArcSpec& src, ArcSpec& dst) {
    if (src.opacity <= kFrameAlphaFilter) return false;
    dst = src;
    return true;
}

// Interpolation of two poses. Decor cross-fades in opacity instead of
// geometry, exactly like engine.ts blendPose(). Entries at or below the frame
// filter thresholds are pruned: every later blend only multiplies their
// opacity by a factor in [0, 1] and leaves r unchanged, so they can never pass
// sample()'s >0.01 / >0.0005 filters again. This keeps the fixed-capacity
// storage safe when a caller interrupts morphs repeatedly.
void blendPose(const Pose& a, const Pose& b, double t, Pose& out) {
    const double keepA = 1.0 - t;
    blendSilhouette(a.sil, b.sil, t, out.sil);
    out.offX = lerp(a.offX, b.offX, t);
    out.offY = lerp(a.offY, b.offY, t);
    out.gaze.yaw = lerp(a.gaze.yaw, b.gaze.yaw, t);
    out.gaze.pitch = lerp(a.gaze.pitch, b.gaze.pitch, t);
    out.gaze.roll = lerp(a.gaze.roll, b.gaze.roll, t);
    out.split = lerp(a.split, b.split, t);
    lerpEyeCfg(a.eyes[0], b.eyes[0], t, out.eyes[0]);
    lerpEyeCfg(a.eyes[1], b.eyes[1], t, out.eyes[1]);
    out.eyeAlpha = lerp(a.eyeAlpha, b.eyeAlpha, t);
    out.bodyAlpha = lerp(a.bodyAlpha, b.bodyAlpha, t);

    out.dotCount = 0;
    for (int i = 0; i < a.dotCount && out.dotCount < kMaxDots; ++i) {
        DotRender d = a.dots[i];
        d.opacity *= keepA;
        if (copyDot(d, out.dots[out.dotCount])) ++out.dotCount;
    }
    for (int i = 0; i < b.dotCount && out.dotCount < kMaxDots; ++i) {
        DotRender d = b.dots[i];
        d.opacity *= t;
        if (copyDot(d, out.dots[out.dotCount])) ++out.dotCount;
    }

    out.arcCount = 0;
    for (int i = 0; i < a.arcCount && out.arcCount < kMaxArcs; ++i) {
        ArcSpec s = a.arcs[i];
        s.opacity *= keepA;
        if (copyArc(s, out.arcs[out.arcCount])) ++out.arcCount;
    }
    for (int i = 0; i < b.arcCount && out.arcCount < kMaxArcs; ++i) {
        ArcSpec s = b.arcs[i];
        s.opacity *= t;
        if (copyArc(s, out.arcs[out.arcCount])) ++out.arcCount;
    }

    // The notification belongs to one of the two states; it does not blend.
    if (t < 0.5) {
        out.hasNotif = a.hasNotif;
        if (a.hasNotif) {
            out.notifX = a.notifX;
            out.notifY = a.notifY;
            out.notifR = a.notifR;
            out.notifNotch = a.notifNotch;
        }
        out.dotsBehind = a.dotsBehind;
    } else {
        out.hasNotif = b.hasNotif;
        if (b.hasNotif) {
            out.notifX = b.notifX;
            out.notifY = b.notifY;
            out.notifR = b.notifR;
            out.notifNotch = b.notifNotch;
        }
        out.dotsBehind = b.dotsBehind;
    }
}

constexpr Look kNoLook = {0.0, 0.0, 0.0, 0.0, 1.0};

Look lerpLook(const Look& a, const Look& b, double t) {
    Look out;
    out.yaw = lerp(a.yaw, b.yaw, t);
    out.pitch = lerp(a.pitch, b.pitch, t);
    out.mix = lerp(a.mix, b.mix, t);
    out.spin = lerp(a.spin, b.spin, t);
    out.wander = lerp(a.wander, b.wander, t);
    return out;
}

// Horizontal mirror (x -> -x) of a pose in screen coordinates. Every
// component matches what mirroring the rendered Bloub frame would produce:
//  - radial profile mirrored around the vertical axis (i -> 32 - i), rotation
//    and horizontal offset/translation negated;
//  - gaze yaw and roll negated (pitch unchanged), eyes swapped with their tilt
//    negated;
//  - dots/notification mirrored in x, teardrop rotation negated;
//  - arc ellipse tilt negated and parameter run reversed (phase -> pi - phase,
//    speed and sweep negated), which mirrors x while keeping y and z/side.
void mirrorPose(Pose& p) {
    Silhouette sil = p.sil;
    for (int i = 0; i < kProfileSamples; ++i) {
        const int src = (kProfileSamples / 2 - i + kProfileSamples) % kProfileSamples;
        sil.radii[i] = p.sil.radii[src];
    }
    sil.rot = -p.sil.rot;
    sil.cx = -p.sil.cx;
    p.sil = sil;

    p.offX = -p.offX;
    p.gaze.yaw = -p.gaze.yaw;
    p.gaze.roll = -p.gaze.roll;

    const EyeCfg left = p.eyes[0];
    const EyeCfg right = p.eyes[1];
    p.eyes[0] = right;
    p.eyes[0].tilt = -right.tilt;
    p.eyes[1] = left;
    p.eyes[1].tilt = -left.tilt;

    for (int i = 0; i < p.dotCount; ++i) {
        p.dots[i].x = -p.dots[i].x;
        p.dots[i].rot = -p.dots[i].rot;
    }
    if (p.hasNotif) p.notifX = -p.notifX;

    for (int i = 0; i < p.arcCount; ++i) {
        ArcSeed& s = p.arcs[i].seed;
        s.tilt = -s.tilt;
        s.speed = -s.speed;
        s.phase = kPi - s.phase;
        s.sweep = -s.sweep;
        s.cx = -s.cx;
    }
}

}  // namespace

BotEngine::BotEngine(double scale, StateId initial, ExpressionId initialExpression)
    : m_scale(scale)
    , m_cur(initial)
    , m_prev(initial)
    , m_mirror(false)
    , m_prevMirror(false)
    , m_mirrorFromMix(0.0)
    , m_hasPrev(false)
    , m_hasDepartFige(false)
    , m_tCur(0.0)
    , m_tPrev(0.0)
    , m_blinkAt(-10.0)
    , m_blinkHeld(false)
    , m_blinkHoldAt(-10.0)
    , m_lidFrom(1.0)
    , m_expr(initialExpression)
    , m_exprPrev(initialExpression)
    , m_hasExprPrev(false)
    , m_exprAt(-10.0)
    , m_look(kNoLook)
    , m_lookPrev(kNoLook)
    , m_lookAt(-10.0)
    , m_lookMorph(kLookMorph)
{
}

void BotEngine::setExpression(ExpressionId id, double now) {
    if (id == m_expr) return;
    m_exprPrev = m_expr;
    m_hasExprPrev = true;
    m_expr = id;
    m_exprAt = now;
}

BotExpression BotEngine::exprAtTime(double now) const {
    if (!m_hasExprPrev) return bloub::expression(m_expr);
    const double k = (now - m_exprAt) / kShapeMorph;
    if (k >= 1.0) return bloub::expression(m_expr);
    const double t = easeOutQuint(clamp(k));
    return blendExpression(bloub::expression(m_exprPrev), bloub::expression(m_expr), t);
}

void BotEngine::setLook(const Look& look, double now, double morph) {
    const double sum = look.yaw + look.pitch + look.mix + look.spin + look.wander;
    if (!isFiniteNumber(sum)) return;
    m_lookPrev = lookAtTime(now);
    m_look = look;
    m_lookAt = now;
    m_lookMorph = morph;
}

void BotEngine::setLook(const Look* look, double now, double morph) {
    if (!look) {
        clearLook(now, morph);
        return;
    }
    setLook(*look, now, morph);
}

void BotEngine::clearLook(double now, double morph) {
    m_lookPrev = lookAtTime(now);
    m_look = kNoLook;
    m_lookAt = now;
    m_lookMorph = morph;
}

void BotEngine::setBlinkHold(bool hold, double now) {
    if (hold == m_blinkHeld) return;
    const double current = blinkHoldOverlay(now);
    m_blinkHeld = hold;
    m_lidFrom = current;
    m_blinkHoldAt = now;
}

Look BotEngine::lookAtTime(double now) const {
    const double k = (now - m_lookAt) / m_lookMorph;
    if (k >= 1.0) return m_look;
    return lerpLook(m_lookPrev, m_look, easeOutQuint(clamp(k)));
}

void BotEngine::posed(const StateDef& def, double t, const BotExpression& expr, Pose& out,
                      bool mirror) const {
    statePose(def.id, t, out);
    if (def.baseFace) {
        out.gaze = expr.gaze;
        out.split = expr.split;
        out.eyes[0] = expr.eyes[0];
        out.eyes[1] = expr.eyes[1];
    }
    if (mirror) mirrorPose(out);
}

double BotEngine::mirrorMixAt(double now) const {
    const double target = m_mirror ? 1.0 : 0.0;
    const double since = now - m_tCur;
    const double morph = stateDef(m_cur).morph;
    if (since >= morph) return target;
    return lerp(m_mirrorFromMix, target, easeOutQuint(clamp(since / morph)));
}

double BotEngine::blinkHoldOverlay(double now) const {
    // 1 = no hold (natural lid), 0 = fully closed. Ramp along Bloub's blink
    // schedule shape: close linear over 0.081 s, open linear over 0.099 s.
    const double target = m_blinkHeld ? 0.0 : 1.0;
    if (m_lidFrom == target) return target;
    const double duration = (m_blinkHeld ? 0.081 : 0.099) * bfabs(target - m_lidFrom);
    if (duration <= 0.0) return target;
    const double k = clamp((now - m_blinkHoldAt) / duration);
    return lerp(m_lidFrom, target, k);
}

const Pose* BotEngine::origine(double now, const BotExpression& expr) {
    if (m_hasDepartFige) return &m_departFige;
    if (!m_hasPrev) return nullptr;
    const StateDef& prevDef = stateDef(m_prev);
    posed(prevDef, max0(now - m_tPrev), expr, m_poseOrig, m_prevMirror);
    return &m_poseOrig;
}

void BotEngine::poseComposee(double now, Pose& out) {
    const StateDef& def = stateDef(m_cur);
    const BotExpression expr = exprAtTime(now);
    posed(def, max0(now - m_tCur), expr, m_poseCur, m_mirror);
    const double since = now - m_tCur;
    if (since >= def.morph) {
        out = m_poseCur;
        return;
    }
    const Pose* orig = origine(now, expr);
    if (!orig) {
        out = m_poseCur;
        return;
    }
    const double ratio = easeOutQuint(clamp(since / def.morph));
    blendPose(*orig, m_poseCur, ratio, out);
}

void BotEngine::setState(StateId id, double now, bool mirror) {
    if (id == m_cur && mirror == m_mirror) return;
    const double currentMix = mirrorMixAt(now);
    const double morph = stateDef(m_cur).morph;
    const bool enPleinFondu = m_hasPrev && (now - m_tCur) < morph;
    if (enPleinFondu) {
        poseComposee(now, m_poseOut);
        m_departFige = m_poseOut;
        m_hasDepartFige = true;
    } else {
        m_hasDepartFige = false;
    }
    m_prev = m_cur;
    m_prevMirror = m_mirror;
    m_hasPrev = true;
    m_tPrev = m_tCur;
    m_cur = id;
    m_mirror = mirror;
    m_mirrorFromMix = currentMix;
    m_tCur = now;
    if (stateDef(id).blinkIn) m_blinkAt = now;
}

void BotEngine::reset(StateId id, double now, bool mirror) {
    m_cur = id;
    m_mirror = mirror;
    m_prevMirror = mirror;
    m_mirrorFromMix = mirror ? 1.0 : 0.0;
    m_hasPrev = false;
    m_hasDepartFige = false;
    m_tCur = now;
    m_tPrev = now;
    m_blinkAt = -10.0;
    m_blinkHeld = false;
    m_blinkHoldAt = -10.0;
    m_lidFrom = 1.0;
}

void BotEngine::buildFrame(const Pose& pose, double now) {
    const double R = m_scale;
    BotFrame& frame = m_frame;

    const bool alive = pose.eyeAlpha > kFrameAlphaFilter;
    const Look look = lookAtTime(now);
    Liveliness life;
    liveliness(now, alive ? look.wander : 0.0, alive, life);
    const double mirrorFactor = mirrorMixAt(now);
    if (mirrorFactor > 0.0) {
        // Mirror the random head drift/driftX so a settled mirrored state is the
        // exact horizontal mirror of its unmirrored twin; lid/breath/driftY are
        // vertically symmetric and stay unchanged. The factor ramps over the
        // state's morph so entering/leaving WINK_LEFT never jumps the gaze.
        const double sign = 1.0 - 2.0 * mirrorFactor;
        life.dYaw *= sign;
        life.dRoll *= sign;
        life.driftX *= sign;
    }

    const HeadGaze gaze = {
        lerp(pose.gaze.yaw, look.yaw, look.mix) + life.dYaw - look.spin,
        lerp(pose.gaze.pitch, look.pitch, look.mix) + life.dPitch,
        pose.gaze.roll + life.dRoll,
    };

    const double forced = clamp((now - m_blinkAt) / 0.2);
    const double forcedLid = forced < 1.0 ? bfabs(forced * 2.0 - 1.0) : 1.0;
    double lid = life.lid < forcedLid ? life.lid : forcedLid;
    const double holdOverlay = blinkHoldOverlay(now);
    if (holdOverlay < lid) lid = holdOverlay;

    const double offX = pose.offX + life.driftX;
    const double offY = pose.offY + life.driftY;

    // --- body -------------------------------------------------------------
    const Silhouette& psil = pose.sil;
    const double cr = bcos(psil.rot);
    const double sr = bsin(psil.rot);
    Point pts[kProfileSamples];
    const double scx = psil.cx + offX;
    const double scy = psil.cy + offY;
    const double ssy = psil.sy * life.breath;
    for (int i = 0; i < kProfileSamples; ++i) {
        const double angle = (static_cast<double>(i) / static_cast<double>(kProfileSamples)) * kTau;
        const double x = psil.radii[i] * bcos(angle);
        const double y = psil.radii[i] * bsin(angle);
        const double rx = x * cr - y * sr;
        const double ry = x * sr + y * cr;
        pts[i].x = (rx * psil.sx + scx) * R;
        pts[i].y = (ry * ssy + scy) * R;
    }
    constexpr double tension = 1.0 / 6.0;
    for (int i = 0; i < kProfileSamples; ++i) {
        const Point& p0 = pts[(i + kProfileSamples - 1) % kProfileSamples];
        const Point& p1 = pts[i];
        const Point& p2 = pts[(i + 1) % kProfileSamples];
        const Point& p3 = pts[(i + 2) % kProfileSamples];
        frame.bodyP[i].x = r2(p1.x);
        frame.bodyP[i].y = r2(p1.y);
        frame.bodyC1[i].x = r2(p1.x + (p2.x - p0.x) * tension);
        frame.bodyC1[i].y = r2(p1.y + (p2.y - p0.y) * tension);
        frame.bodyC2[i].x = r2(p2.x - (p3.x - p1.x) * tension);
        frame.bodyC2[i].y = r2(p2.y - (p3.y - p1.y) * tension);
    }
    frame.bodyAlpha = pose.bodyAlpha;

    // --- eyes -------------------------------------------------------------
    frame.eyeCount = 0;
    if (pose.eyeAlpha > kFrameAlphaFilter) {
        EyePose3 poses[2];
        eyePoses(gaze, R, pose.split, poses);
        for (int i = 0; i < 2 && frame.eyeCount < 2; ++i) {
            const EyePose3& e = poses[i];
            if (e.depth <= 0.02) continue;
            const EyeCfg& cfg = pose.eyes[i];
            // On circle shapes decalageDesYeux() is identically zero; the
            // fit term still tracks non-circular state silhouettes.
            const double fit = radiusAtAngle(psil.radii, batan2(e.y, e.x) - psil.rot);
            const double phi = (cfg.tilt * kPi) / 180.0;
            const double cp = bcos(phi);
            const double sp = bsin(phi);
            const double ax = e.a * cp + e.c * sp;
            const double ay = e.b * cp + e.d * sp;
            const double cx2 = -e.a * sp + e.c * cp;
            const double cy2 = -e.b * sp + e.d * cp;
            const double k = blinkScale(lid < cfg.open ? lid : cfg.open);
            RenderedEye& eye = frame.eyes[frame.eyeCount++];
            eye.a = r2(ax);
            eye.b = r2(ay * k);
            eye.c = r2(cx2);
            eye.d = r2(cy2 * k);
            eye.e = r2(e.x * fit + (offX * R));
            eye.f = r2(e.y * fit + (offY * R));
            eye.w = cfg.w * R;
            eye.h = cfg.h * R;
            eye.alpha = pose.eyeAlpha * clamp(e.depth / 0.12);
        }
    }

    // --- decor ------------------------------------------------------------
    frame.dotCount = 0;
    for (int i = 0; i < pose.dotCount && frame.dotCount < kMaxDots; ++i) {
        const DotRender& p = pose.dots[i];
        if (!(p.opacity > kFrameAlphaFilter && p.r > kFrameDotRadiusFilter)) continue;
        DotRender& d = frame.dots[frame.dotCount++];
        d = p;
        d.x = (p.x + offX) * R;
        d.y = (p.y + offY) * R;
        d.r = p.r * R;
    }
    frame.dotsBehind = pose.dotsBehind;

    if (pose.hasNotif) {
        const double nFit = radiusAtAngle(psil.radii, batan2(pose.notifY, pose.notifX) - psil.rot);
        const double nx = (pose.notifX * nFit + offX) * R;
        const double ny = (pose.notifY * nFit + offY) * R;
        frame.hasNotif = true;
        frame.notifX = nx;
        frame.notifY = ny;
        frame.notifR = pose.notifR * R;
        frame.hasNotch = true;
        frame.notchX = nx;
        frame.notchY = ny;
        frame.notchR = pose.notifNotch * R;
    } else {
        frame.hasNotif = false;
        frame.notifX = 0.0;
        frame.notifY = 0.0;
        frame.notifR = 0.0;
        frame.hasNotch = false;
        frame.notchX = 0.0;
        frame.notchY = 0.0;
        frame.notchR = 0.0;
    }

    frame.arcCount = 0;
    for (int i = 0; i < pose.arcCount && frame.arcCount < kMaxArcs; ++i) {
        const ArcSpec& a = pose.arcs[i];
        if (a.opacity > kFrameAlphaFilter) {
            frame.arcs[frame.arcCount++] = a;
        }
    }
}

const BotFrame& BotEngine::sample(double now) {
    const StateDef& def = stateDef(m_cur);
    const BotExpression expr = exprAtTime(now);
    posed(def, max0(now - m_tCur), expr, m_poseCur, m_mirror);

    const Pose* pose = &m_poseCur;
    const double since = now - m_tCur;
    if (since < def.morph) {
        const Pose* orig = origine(now, expr);
        if (orig) {
            const double ratio = easeOutQuint(clamp(since / def.morph));
            blendPose(*orig, m_poseCur, ratio, m_poseOut);
            pose = &m_poseOut;
        }
    }
    buildFrame(*pose, now);
    return m_frame;
}

}  // namespace bloub
