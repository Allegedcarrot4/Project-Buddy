#ifndef BLOUB_ENGINE_H
#define BLOUB_ENGINE_H

#include "bloub_data.h"
#include "bloub_types.h"

namespace bloub {

// Portable C++ port of Bloub's pure-time BotEngine (commit b4bb3c1, MIT),
// configured for the Circle customizer body (custom eye-fit offsets are zero
// on a circle, so no eyefit table is needed).
//
// The engine owns its scratch poses and output frame so callers never place a
// multi-kilobyte Pose/BotFrame on the ESP32 task stack. Instantiate BotEngine on
// the heap (FaceAnimation owns one with new).
class BotEngine {
public:
    explicit BotEngine(double scale = 70.0, StateId initial = StateId::Idle,
                       ExpressionId initialExpression = ExpressionId::Neutre);

    // Dated setters, matching Bloub's BotEngine contract: call them outside
    // sampling, never while reading a frame. `mirror` selects the horizontal
    // mirror of the state pose (used for the legacy WINK_LEFT, the mirror of
    // Bloub's `wink`, whose closed eye is on the viewer's right).
    void setState(StateId id, double now, bool mirror = false);
    void reset(StateId id, double now, bool mirror = false);
    void setExpression(ExpressionId id, double now);
    void setLook(const Look& look, double now, double morph = kLookMorph);
    void setLook(const Look* look, double now, double morph = kLookMorph);  // nullptr releases
    void clearLook(double now, double morph = kLookMorph);
    // Hold the eyes closed (or release) using Bloub's own blink lid curve:
    // closing takes the 0.081 s closing half of a 0.18 s Bloub blink and opening
    // the 0.099 s opening half. While held, liveness reaches its natural blink
    // lid but is clamped shut. Default off: frames are bit-identical to Bloub.
    void setBlinkHold(bool hold, double now);

    StateId state() const { return m_cur; }
    bool mirrored() const { return m_mirror; }
    ExpressionId expression() const { return m_expr; }
    double scale() const { return m_scale; }
    bool blinkHeld() const { return m_blinkHeld; }

    // Pure function of `now` given the dated setter state. Returns a reference
    // to the engine-owned frame, valid until the next sample() call.
    const BotFrame& sample(double now);
    const BotFrame& frame() const { return m_frame; }

private:
    void posed(const StateDef& def, double t, const BotExpression& expr, Pose& out,
               bool mirror) const;
    BotExpression exprAtTime(double now) const;
    Look lookAtTime(double now) const;
    double mirrorMixAt(double now) const;
    double blinkHoldOverlay(double now) const;
    const Pose* origine(double now, const BotExpression& expr);
    void poseComposee(double now, Pose& out);
    void buildFrame(const Pose& pose, double now);

    double m_scale;
    StateId m_cur;
    StateId m_prev;
    bool m_mirror;
    bool m_prevMirror;
    double m_mirrorFromMix;
    bool m_hasPrev;
    bool m_hasDepartFige;
    double m_tCur;
    double m_tPrev;
    double m_blinkAt;
    bool m_blinkHeld;
    double m_blinkHoldAt;
    double m_lidFrom;

    ExpressionId m_expr;
    ExpressionId m_exprPrev;
    bool m_hasExprPrev;
    double m_exprAt;

    Look m_look;
    Look m_lookPrev;
    double m_lookAt;
    double m_lookMorph;

    // Engine-owned scratch storage (kept off the task stack).
    Pose m_poseCur;
    Pose m_poseOrig;
    Pose m_poseOut;
    Pose m_departFige;
    BotFrame m_frame;
};

}  // namespace bloub

#endif  // BLOUB_ENGINE_H
