#include "face_animation.h"

// Face geometry for 320x172 landscape display
// One big upright white circle face (bleeds evenly off the top & bottom
// edges) with two identical upright black pill eyes cut out of it.
// No mouth anywhere: the face is only the circle and the two eyes.
static constexpr int16_t FACE_CENTER_X = 160;  // Horizontal center
static constexpr int16_t FACE_CENTER_Y = 86;   // Vertical center

FaceAnimation::FaceAnimation(DisplayManager* display)
    : m_display(display)
    , m_current_state(FaceState::IDLE)
    , m_previous_state(FaceState::IDLE)
    , m_state_start_ms(0)
    , m_last_blink_ms(0)
    , m_blink_interval_ms(0)
    , m_blink_double(false)
    , m_blink_phase_ms(0)
    , m_last_look_ms(0)
    , m_look_interval_ms(LOOK_INTERVAL_MS)
    , m_gaze_from_x(0.0f)
    , m_gaze_from_y(0.0f)
    , m_gaze_to_x(0.0f)
    , m_gaze_to_y(0.0f)
    , m_gaze_start_ms(0)
    , m_wink_start_ms(0)
    , m_wink_side(0)
    , m_dizzy_start_ms(0)
    , m_transition_start_ms(0)
    , m_transition_active(false)
{
    // Seed random with a changing value
    randomSeed(analogRead(0));
    // Schedule first blink and first idle glance
    m_blink_interval_ms = randomBlinkInterval();
    m_last_blink_ms = millis();
    m_last_look_ms = m_last_blink_ms;
    m_state_start_ms = m_last_blink_ms;

    // Resting pose: both eyes fully open. Used as the morph source for the
    // very first expression switch so nothing pops into place.
    m_from_L = m_drawn_L = leftEye(0, 0, 0.0f);
    m_from_R = m_drawn_R = rightEye(0, 0, 0.0f);
}

FaceAnimation::~FaceAnimation() {
}

FaceAnimation::EyePose FaceAnimation::leftEye(int16_t dx, int16_t dy, float lid) {
    return makePose(FACE_CENTER_X - EYE_SEP / 2 + dx,
                    FACE_CENTER_Y + dy,
                    EYE_THICKNESS, EYE_LENGTH, lid);
}

FaceAnimation::EyePose FaceAnimation::rightEye(int16_t dx, int16_t dy, float lid) {
    return makePose(FACE_CENTER_X + EYE_SEP / 2 + dx,
                    FACE_CENTER_Y + dy,
                    EYE_THICKNESS, EYE_LENGTH, lid);
}

void FaceAnimation::setState(FaceState state) {
    uint32_t now = millis();
    bool changed = (state != m_current_state);

    m_previous_state = m_current_state;
    m_current_state = state;

    // Reset state-specific timers on entry
    if (state == FaceState::WINK_LEFT || state == FaceState::WINK_RIGHT) {
        m_wink_start_ms = now;
        m_wink_side = (state == FaceState::WINK_LEFT) ? 0 : 1;
    } else if (state == FaceState::DIZZY) {
        m_dizzy_start_ms = now;
    }

    // Snapshot what is currently on screen so the new expression morphs
    // out of the old one instead of cutting to it. Because the snapshot is
    // the pose drawn on the last frame, a switch that interrupts a running
    // transition simply continues from wherever the eyes are right now.
    if (changed) {
        m_state_start_ms = now;
        m_from_L = m_drawn_L;
        m_from_R = m_drawn_R;
        m_transition_start_ms = now;
        m_transition_active = true;

        // Idle gaze only exists in IDLE: start centered so the eyes ease
        // out of rest instead of inheriting a stale offset.
        m_gaze_from_x = m_gaze_to_x = 0.0f;
        m_gaze_from_y = m_gaze_to_y = 0.0f;
        m_gaze_start_ms = now;

        if (state == FaceState::IDLE) {
            // Give a freshly entered IDLE a quiet moment before the first
            // blink / random glance, and let the entry morph settle first.
            m_last_blink_ms = now;
            m_blink_phase_ms = 0;
            m_last_look_ms = now;
            m_look_interval_ms = LOOK_INTERVAL_MS;
        }
    }
}

uint32_t FaceAnimation::randomBlinkInterval() {
    return BLINK_INTERVAL_MIN_MS +
           random(BLINK_INTERVAL_MAX_MS - BLINK_INTERVAL_MIN_MS);
}

void FaceAnimation::update() {
    uint32_t now = millis();

    // ---- Expire one-shot states (the transition animates the change) ----
    if (m_current_state == FaceState::WINK_LEFT ||
        m_current_state == FaceState::WINK_RIGHT) {
        if (now - m_wink_start_ms >= WINK_DURATION_MS) {
            setState(FaceState::IDLE);
        }
    } else if (m_current_state == FaceState::DIZZY) {
        if (now - m_dizzy_start_ms >= DIZZY_DURATION_MS) {
            setState(FaceState::IDLE);
        }
    }

    // ---- Blink logic (IDLE state only) ----
    if (m_current_state == FaceState::IDLE) {
        if (now - m_last_blink_ms >= m_blink_interval_ms) {
            // Decide if this is a double-blink (~22% chance)
            m_blink_double = (random(100) < 22);
            m_blink_phase_ms = now;
            m_last_blink_ms = now;
            // Next blink scheduled after this blink cycle completes
            m_blink_interval_ms = randomBlinkInterval();
        }
        // Handle double-blink: if double and first blink done, start second
        if (m_blink_double && now - m_blink_phase_ms >= BLINK_DURATION_MS + 80) {
            m_blink_double = false;
            m_blink_phase_ms = now;
        }
    }

    // ---- Idle look-around ----
    // Pick a new random gaze target; the eyes glide toward it over
    // GAZE_MOVE_MS (see currentGazeX/Y) instead of jumping there.
    if (m_current_state == FaceState::IDLE) {
        if (now - m_last_look_ms >= m_look_interval_ms) {
            m_last_look_ms = now;
            m_gaze_from_x = lerpFloat(m_gaze_from_x, m_gaze_to_x, gazeProgress(now));
            m_gaze_from_y = lerpFloat(m_gaze_from_y, m_gaze_to_y, gazeProgress(now));
            m_gaze_to_x = static_cast<float>(random(-8, 9));
            m_gaze_to_y = static_cast<float>(random(-4, 5));
            m_gaze_start_ms = now;
            m_look_interval_ms = LOOK_INTERVAL_MS + random(-1000, 1000);
        }
    }

    render();
}

void FaceAnimation::render() {
    uint32_t now = millis();

    // Target poses for the current expression
    EyePose target_l, target_r;
    computeTarget(target_l, target_r);

    // Transition progress: 0 at the moment of the switch, 1 when settled.
    // easeInOut has zero velocity AND zero acceleration at both ends, so the
    // morph blends out of the old motion and into the new one without a
    // visible start/stop jerk.
    float t = 1.0f;
    if (m_transition_active) {
        uint32_t elapsed = now - m_transition_start_ms;
        if (elapsed >= TRANSITION_MS) {
            m_transition_active = false;
            t = 1.0f;
        } else {
            t = easeInOut(static_cast<float>(elapsed) / TRANSITION_MS);
        }
    }

    // Morph between the previous expression and the new one
    EyePose left = lerpPose(m_from_L, target_l, t);
    EyePose right = lerpPose(m_from_R, target_r, t);

    // Black screen -> white face circle -> black eyes cut out of it.
    // Nothing else is drawn: the face has no mouth in any state.
    m_display->clearScreen(COLOR_BLACK);
    drawFaceCircle();
    drawEye(left);
    drawEye(right);

    // Remember what is on screen for the next expression switch
    m_drawn_L = left;
    m_drawn_R = right;
}

// ---------------------------------------------------------------------------
// Target pose computation - one function per expression, no drawing
// ---------------------------------------------------------------------------

void FaceAnimation::computeTarget(EyePose& left, EyePose& right) {
    switch (m_current_state) {
        case FaceState::IDLE:        computeIdle(left, right); break;
        case FaceState::BLINK:       computeBlink(left, right); break;
        case FaceState::WINK_LEFT:   computeWinkLeft(left, right); break;
        case FaceState::WINK_RIGHT:  computeWinkRight(left, right); break;
        case FaceState::DIZZY:       computeDizzy(left, right); break;
        case FaceState::LOOK_LEFT:   computeLookLeft(left, right); break;
        case FaceState::LOOK_RIGHT:  computeLookRight(left, right); break;
        case FaceState::LOOK_UP:     computeLookUp(left, right); break;
        case FaceState::LOOK_DOWN:   computeLookDown(left, right); break;
        case FaceState::LISTENING:   computeListening(left, right); break;
        case FaceState::THINKING:    computeThinking(left, right); break;
        case FaceState::SPEAKING:    computeSpeaking(left, right); break;
        case FaceState::ERROR:       computeError(left, right); break;
    }
}

void FaceAnimation::computeIdle(EyePose& left, EyePose& right) {
    uint32_t now = millis();

    // Blink lid value (0 = open, 1 = closed)
    float lid = 0.0f;
    if (now - m_blink_phase_ms < BLINK_DURATION_MS) {
        lid = lidCurve(now - m_blink_phase_ms, BLINK_DURATION_MS);
    }

    int16_t gx = currentGazeX(now);
    int16_t gy = currentGazeY(now);
    left = leftEye(gx, gy, lid);
    right = rightEye(gx, gy, lid);
}

void FaceAnimation::computeBlink(EyePose& left, EyePose& right) {
    // Both eyes fully closed (lid 1.0 flattens them into thin horizontal bars)
    left = leftEye(0, 0, 1.0f);
    right = rightEye(0, 0, 1.0f);
}

void FaceAnimation::computeWinkLeft(EyePose& left, EyePose& right) {
    uint32_t elapsed = millis() - m_wink_start_ms;
    float lid = lidCurve(elapsed, WINK_DURATION_MS);
    left = leftEye(0, 0, lid);
    right = rightEye(0, 0, 0.0f);
}

void FaceAnimation::computeWinkRight(EyePose& left, EyePose& right) {
    uint32_t elapsed = millis() - m_wink_start_ms;
    float lid = lidCurve(elapsed, WINK_DURATION_MS);
    left = leftEye(0, 0, 0.0f);
    right = rightEye(0, 0, lid);
}

void FaceAnimation::computeDizzy(EyePose& left, EyePose& right) {
    uint32_t elapsed = millis() - m_dizzy_start_ms;
    float e = static_cast<float>(elapsed);

    // Spin radius ramps up from 0 so the orbit starts at the resting pose
    // and accelerates smoothly (no sudden sideways snap into the spin).
    float ramp = 1.0f;
    if (elapsed < DIZZY_SPIN_RAMP_MS) {
        ramp = easeInOut(e / DIZZY_SPIN_RAMP_MS);
    }

    // Eyes spin in opposite directions around their resting spots
    float angle = e * 0.013f; // radians per ms
    const float spin_r = 8.0f * ramp; // how far the eyes orbit from base

    int16_t lx = FACE_CENTER_X - EYE_SEP / 2 + roundToInt(cosf(angle) * spin_r);
    int16_t ly = FACE_CENTER_Y + roundToInt(sinf(angle) * spin_r);
    int16_t rx = FACE_CENTER_X + EYE_SEP / 2 + roundToInt(cosf(angle + PI) * spin_r);
    int16_t ry = FACE_CENTER_Y + roundToInt(sinf(angle + PI) * spin_r);

    // Slight squash while dizzy, also eased in from full height
    float squash = 1.0f - 0.15f * ramp * (0.5f - 0.5f * cosf(e * 0.006f));
    int16_t squashed_len = roundToInt(EYE_LENGTH * squash);

    left = makePose(lx, ly, EYE_THICKNESS, squashed_len, 0.0f);
    right = makePose(rx, ry, EYE_THICKNESS, squashed_len, 0.0f);
}

void FaceAnimation::computeLookLeft(EyePose& left, EyePose& right) {
    left = leftEye(-10, 0, 0.0f);
    right = rightEye(-10, 0, 0.0f);
}

void FaceAnimation::computeLookRight(EyePose& left, EyePose& right) {
    left = leftEye(10, 0, 0.0f);
    right = rightEye(10, 0, 0.0f);
}

void FaceAnimation::computeLookUp(EyePose& left, EyePose& right) {
    left = leftEye(0, -6, 0.0f);
    right = rightEye(0, -6, 0.0f);
}

void FaceAnimation::computeLookDown(EyePose& left, EyePose& right) {
    left = leftEye(0, 6, 0.0f);
    right = rightEye(0, 6, 0.0f);
}

void FaceAnimation::computeListening(EyePose& left, EyePose& right) {
    // Attentive eyes: both identical eyes gently widen and relax
    // (~1.6 s cycle) so LISTENING reads as alive and visibly different
    // from the other states. No mouth.
    float e = static_cast<float>(millis() - m_state_start_ms);
    float wave = 0.5f - 0.5f * cosf(e * 0.003927f);
    int16_t h = EYE_LENGTH + roundToInt(4.0f * wave);
    left = leftEye(0, 0, 0.0f);
    right = rightEye(0, 0, 0.0f);
    left.h = h;
    right.h = h;
}

void FaceAnimation::computeThinking(EyePose& left, EyePose& right) {
    // Thinking gaze: both eyes glance up-left and drift there slowly,
    // like pondering. Both eyes stay identical, level and symmetric.
    float e = static_cast<float>(millis() - m_state_start_ms);
    int16_t dx = roundToInt(-3.0f + 2.0f * sinf(e * 0.0021f));
    int16_t dy = roundToInt(-5.0f + 1.5f * sinf(e * 0.0029f));
    left = leftEye(dx, dy, 0.0f);
    right = rightEye(dx, dy, 0.0f);
}

void FaceAnimation::computeSpeaking(EyePose& left, EyePose& right) {
    // Speaking: both eyes bob together in a gentle talk rhythm
    // (~0.57 s cycle) - eyes only, no mouth, never a smile.
    float e = static_cast<float>(millis() - m_state_start_ms);
    int16_t dy = roundToInt(2.0f * sinf(e * 0.011f));
    left = leftEye(0, dy, 0.0f);
    right = rightEye(0, dy, 0.0f);
}

void FaceAnimation::computeError(EyePose& left, EyePose& right) {
    // Neutral but distinct - eyes narrowed into short horizontal slits
    left = leftEye(0, 0, 0.8f);
    right = rightEye(0, 0, 0.8f);
}

// ---------------------------------------------------------------------------
// Drawing
// ---------------------------------------------------------------------------

void FaceAnimation::drawFaceCircle() {
    // Big white circle; radius > half the screen height so it bleeds off the
    // top and bottom edges (Arduino_GFX clips the off-screen parts).
    m_display->fillCircle(FACE_CENTER_X, FACE_CENTER_Y, FACE_CIRCLE_R, COLOR_WHITE);
}

/**
 * Draw one eye as an upright black pill (rounded top/bottom, straight sides).
 *
 * @param eye  EyePose: center, w = width, h = open height, lid 0..1.
 *             The lid closes the eye by flattening its height down to
 *             EYE_CLOSED_HEIGHT (a thin horizontal bar); the width stays.
 */
void FaceAnimation::drawEye(const EyePose& eye) {
    float lid = eye.lid;
    if (lid < 0.0f) lid = 0.0f;
    if (lid > 1.0f) lid = 1.0f;

    float width = static_cast<float>(eye.w);
    float height = eye.h * (1.0f - lid) + EYE_CLOSED_HEIGHT * lid;

    // Pill = disks of radius r swept along its longer axis.
    bool vertical = (height >= width);
    float thickness = vertical ? width : height;   // diameter of the caps
    float span = vertical ? (height - width) : (width - height);
    if (span < 0.0f) span = 0.0f;

    int16_t radius = static_cast<int16_t>(thickness * 0.5f + 0.5f);
    if (radius < 1) radius = 1;

    float half_seg = span * 0.5f;

    // Stamp overlapping filled circles from one cap center to the other.
    // Step <= radius/2 keeps the silhouette smooth; integer coordinates keep
    // the monochrome outline crisp.
    int16_t step = radius / 2;
    if (step < 1) step = 1;

    int16_t seg = static_cast<int16_t>(span + 0.5f);
    int16_t steps = (seg + step - 1) / step; // ceil(seg / step)
    if (steps < 1) steps = 1;

    for (int16_t i = 0; i <= steps; ++i) {
        float t = static_cast<float>(i) / steps;   // 0 .. 1 along the axis
        float along = -half_seg + span * t;        // centered on the eye
        int16_t px = eye.cx;
        int16_t py = eye.cy;
        if (vertical) {
            py = static_cast<int16_t>(eye.cy + along);
        } else {
            px = static_cast<int16_t>(eye.cx + along);
        }
        m_display->fillCircle(px, py, radius, COLOR_BLACK);
    }
}

// ---------------------------------------------------------------------------
// Math helpers
// ---------------------------------------------------------------------------

float FaceAnimation::smoothstep(float t) {
    if (t < 0.0f) t = 0.0f;
    if (t > 1.0f) t = 1.0f;
    return t * t * (3.0f - 2.0f * t);
}

// Quintic ease-in-out (smootherstep): zero velocity and zero acceleration
// at both ends, so morphs start and settle without any perceptible jerk.
float FaceAnimation::easeInOut(float t) {
    if (t < 0.0f) t = 0.0f;
    if (t > 1.0f) t = 1.0f;
    return t * t * t * (t * (t * 6.0f - 15.0f) + 10.0f);
}

float FaceAnimation::gazeProgress(uint32_t now) const {
    uint32_t elapsed = now - m_gaze_start_ms;
    if (elapsed >= GAZE_MOVE_MS) return 1.0f;
    return easeInOut(static_cast<float>(elapsed) / GAZE_MOVE_MS);
}

int16_t FaceAnimation::currentGazeX(uint32_t now) const {
    return roundToInt(lerpFloat(m_gaze_from_x, m_gaze_to_x, gazeProgress(now)));
}

int16_t FaceAnimation::currentGazeY(uint32_t now) const {
    return roundToInt(lerpFloat(m_gaze_from_y, m_gaze_to_y, gazeProgress(now)));
}

// Lid curve: close quickly (40% of duration), reopen slower (60%).
// Returns 0 = fully open, 1 = fully closed; 0 once the duration has elapsed.
float FaceAnimation::lidCurve(uint32_t elapsed, uint32_t duration) {
    if (elapsed >= duration) return 0.0f;
    uint32_t close_ms = (duration * 2) / 5;
    uint32_t open_ms = duration - close_ms;
    if (elapsed < close_ms) {
        return smoothstep(static_cast<float>(elapsed) / close_ms);
    }
    return 1.0f - smoothstep(static_cast<float>(elapsed - close_ms) / open_ms);
}

float FaceAnimation::lerpFloat(float a, float b, float t) {
    return a + (b - a) * t;
}

int16_t FaceAnimation::lerpInt(int16_t a, int16_t b, float t) {
    // Coordinates/offsets can be negative, so round to nearest either way
    return roundToInt(static_cast<float>(a) + (static_cast<float>(b) - a) * t);
}

int16_t FaceAnimation::roundToInt(float v) {
    return static_cast<int16_t>(v >= 0.0f ? v + 0.5f : v - 0.5f);
}

FaceAnimation::EyePose FaceAnimation::lerpPose(const EyePose& a, const EyePose& b, float t) {
    EyePose out;
    out.cx = lerpInt(a.cx, b.cx, t);
    out.cy = lerpInt(a.cy, b.cy, t);
    out.w = lerpInt(a.w, b.w, t);
    out.h = lerpInt(a.h, b.h, t);
    out.lid = lerpFloat(a.lid, b.lid, t);
    return out;
}

FaceAnimation::EyePose FaceAnimation::makePose(int16_t cx, int16_t cy,
                                               int16_t w, int16_t h, float lid) {
    EyePose p;
    p.cx = cx;
    p.cy = cy;
    p.w = w;
    p.h = h;
    p.lid = lid;
    return p;
}
