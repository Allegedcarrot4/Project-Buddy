#include "face_animation.h"

// Face geometry for 320x172 landscape display
// One big white circle face (bleeds off the top & bottom edges) with two
// black slanted pill eyes cut out of it: the Grok Bot app icon look.
static constexpr int16_t FACE_CENTER_X = 160;  // Horizontal center
static constexpr int16_t FACE_CENTER_Y = 86;   // Vertical center

FaceAnimation::FaceAnimation(DisplayManager* display)
    : m_display(display)
    , m_current_state(FaceState::IDLE)
    , m_previous_state(FaceState::IDLE)
    , m_last_blink_ms(0)
    , m_blink_interval_ms(0)
    , m_blink_double(false)
    , m_blink_phase_ms(0)
    , m_last_look_ms(0)
    , m_look_interval_ms(LOOK_INTERVAL_MS)
    , m_eye_offset_x(0)
    , m_eye_offset_y(0)
    , m_wink_start_ms(0)
    , m_wink_side(0)
    , m_dizzy_start_ms(0)
    , m_transition_start_ms(0)
    , m_transition_active(false)
    , m_from_listen_amt(0.0f)
    , m_from_speak_amt(0.0f)
    , m_drawn_listen_amt(0.0f)
    , m_drawn_speak_amt(0.0f)
{
    // Seed random with a changing value
    randomSeed(analogRead(0));
    // Schedule first blink
    m_blink_interval_ms = randomBlinkInterval();
    m_last_blink_ms = millis();

    // Resting pose: both eyes fully open. Used as the morph source for the
    // very first expression switch so nothing pops into place.
    m_from_L = m_drawn_L = leftEye(0, 0, 0.0f);
    m_from_R = m_drawn_R = rightEye(0, 0, 0.0f);
}

FaceAnimation::~FaceAnimation() {
}

FaceAnimation::EyePose FaceAnimation::leftEye(int16_t dx, int16_t dy, float lid) {
    return makePose(FACE_CENTER_X + EYE_LEFT_OFFSET_X + dx,
                    FACE_CENTER_Y + EYE_LEFT_OFFSET_Y + dy,
                    EYE_LEFT_THICKNESS, EYE_LENGTH, lid);
}

FaceAnimation::EyePose FaceAnimation::rightEye(int16_t dx, int16_t dy, float lid) {
    return makePose(FACE_CENTER_X + EYE_RIGHT_OFFSET_X + dx,
                    FACE_CENTER_Y + EYE_RIGHT_OFFSET_Y + dy,
                    EYE_RIGHT_THICKNESS, EYE_LENGTH, lid);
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
    // out of the old one instead of cutting to it.
    if (changed) {
        m_from_L = m_drawn_L;
        m_from_R = m_drawn_R;
        m_from_listen_amt = m_drawn_listen_amt;
        m_from_speak_amt = m_drawn_speak_amt;
        m_transition_start_ms = now;
        m_transition_active = true;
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
    if (m_current_state == FaceState::IDLE) {
        if (now - m_last_look_ms >= m_look_interval_ms) {
            m_last_look_ms = now;
            m_eye_offset_x = random(-8, 9);
            m_eye_offset_y = random(-4, 5);
            m_look_interval_ms = LOOK_INTERVAL_MS + random(-1000, 1000);
        }
    } else if (m_current_state != FaceState::LOOK_LEFT &&
               m_current_state != FaceState::LOOK_RIGHT &&
               m_current_state != FaceState::LOOK_UP &&
               m_current_state != FaceState::LOOK_DOWN) {
        // Reset eye offset when not in a look state
        m_eye_offset_x = 0;
        m_eye_offset_y = 0;
    }

    render();
}

void FaceAnimation::render() {
    uint32_t now = millis();

    // Target poses for the current expression
    EyePose target_l, target_r;
    computeTarget(target_l, target_r);

    // Transition progress: 0 at the moment of the switch, 1 when settled
    float t = 1.0f;
    if (m_transition_active) {
        uint32_t elapsed = now - m_transition_start_ms;
        if (elapsed >= TRANSITION_MS) {
            m_transition_active = false;
            t = 1.0f;
        } else {
            t = smoothstep(static_cast<float>(elapsed) / TRANSITION_MS);
        }
    }

    // Morph between the previous expression and the new one
    EyePose left = lerpPose(m_from_L, target_l, t);
    EyePose right = lerpPose(m_from_R, target_r, t);

    // Decorations grow in (and shrink out) on the same progress curve
    float listen_amt = (m_current_state == FaceState::LISTENING) ? t : 0.0f;
    float listen_out = m_from_listen_amt * (1.0f - t);
    if (listen_out > listen_amt) listen_amt = listen_out;

    float speak_amt = (m_current_state == FaceState::SPEAKING) ? t : 0.0f;
    float speak_out = m_from_speak_amt * (1.0f - t);
    if (speak_out > speak_amt) speak_amt = speak_out;

    // Black screen -> white face circle -> black eyes cut out of it
    m_display->clearScreen(COLOR_BLACK);
    drawFaceCircle();
    drawEye(left);
    drawEye(right);
    if (listen_amt > 0.0f) drawListeningBars(listen_amt);
    if (speak_amt > 0.0f) drawSpeakingWave(speak_amt);

    // Remember what is on screen for the next expression switch
    m_drawn_L = left;
    m_drawn_R = right;
    m_drawn_listen_amt = listen_amt;
    m_drawn_speak_amt = speak_amt;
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

    left = leftEye(m_eye_offset_x, m_eye_offset_y, lid);
    right = rightEye(m_eye_offset_x, m_eye_offset_y, lid);
}

void FaceAnimation::computeBlink(EyePose& left, EyePose& right) {
    // Both eyes fully closed (lid 1.0 draws as a thin slanted line)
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

    // Eyes spin in opposite directions around their resting spots
    float angle = static_cast<float>(elapsed) * 0.013f; // radians per ms
    const int16_t spin_r = 8; // how far the eyes spin from their base spot

    int16_t lx = FACE_CENTER_X + EYE_LEFT_OFFSET_X +
                 static_cast<int16_t>(cosf(angle) * spin_r);
    int16_t ly = FACE_CENTER_Y + EYE_LEFT_OFFSET_Y +
                 static_cast<int16_t>(sinf(angle) * spin_r);
    int16_t rx = FACE_CENTER_X + EYE_RIGHT_OFFSET_X +
                 static_cast<int16_t>(cosf(angle + PI) * spin_r);
    int16_t ry = FACE_CENTER_Y + EYE_RIGHT_OFFSET_Y +
                 static_cast<int16_t>(sinf(angle + PI) * spin_r);

    // Slight squash while dizzy
    float squash = 0.85f + 0.15f * sinf(static_cast<float>(elapsed) * 0.005f);
    int16_t squashed_len = static_cast<int16_t>(EYE_LENGTH * squash);

    left = makePose(lx, ly, EYE_LEFT_THICKNESS, squashed_len, 0.0f);
    right = makePose(rx, ry, EYE_RIGHT_THICKNESS, squashed_len, 0.0f);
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
    // Attentive eyes - fully open, focused forward
    left = leftEye(0, 0, 0.0f);
    right = rightEye(0, 0, 0.0f);
}

void FaceAnimation::computeThinking(EyePose& left, EyePose& right) {
    // Focused eyes with subtle gaze movement
    left = leftEye(m_eye_offset_x, m_eye_offset_y, 0.0f);
    right = rightEye(m_eye_offset_x, m_eye_offset_y, 0.0f);
}

void FaceAnimation::computeSpeaking(EyePose& left, EyePose& right) {
    // Expressive eyes, no mouth (never smile)
    left = leftEye(0, 0, 0.0f);
    right = rightEye(0, 0, 0.0f);
}

void FaceAnimation::computeError(EyePose& left, EyePose& right) {
    // Neutral but distinct - eyes narrowed slightly (slanted slits)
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
 * Draw one eye as a black capsule ("pill") tilted EYE_TILT_DEG from vertical.
 *
 * @param eye  EyePose: center, w = open thickness, h = length, lid 0..1.
 *             The lid closes the eye by narrowing its thickness down to
 *             EYE_CLOSED_THICKNESS (a thin slanted line); the length stays.
 */
void FaceAnimation::drawEye(const EyePose& eye) {
    float lid = eye.lid;
    if (lid < 0.0f) lid = 0.0f;
    if (lid > 1.0f) lid = 1.0f;

    float thickness = eye.w * (1.0f - lid) + EYE_CLOSED_THICKNESS * lid;
    float length = static_cast<float>(eye.h);
    if (length < thickness) length = thickness;

    // Capsule = disks of radius r swept along the eye's major axis.
    // Axis points down-right: (sin tilt, cos tilt).
    const float tilt = EYE_TILT_DEG * (PI / 180.0f);
    const float ux = sinf(tilt);
    const float uy = cosf(tilt);

    int16_t radius = static_cast<int16_t>(thickness * 0.5f + 0.5f);
    if (radius < 1) radius = 1;

    float half_seg = (length - thickness) * 0.5f;
    if (half_seg < 0.0f) half_seg = 0.0f;

    // Stamp overlapping filled circles from one cap center to the other.
    // Step <= radius/2 keeps the silhouette smooth; integer coordinates keep
    // the monochrome outline crisp.
    int16_t step = radius / 2;
    if (step < 1) step = 1;

    int16_t seg = static_cast<int16_t>(half_seg * 2.0f + 0.5f);
    int16_t steps = (seg + step - 1) / step; // ceil(seg / step)
    if (steps < 1) steps = 1;

    for (int16_t i = 0; i <= steps; ++i) {
        float t = static_cast<float>(i) / steps;       // 0 .. 1 along the axis
        float along = -half_seg + half_seg * 2.0f * t; // centered on eye
        int16_t px = static_cast<int16_t>(eye.cx + ux * along);
        int16_t py = static_cast<int16_t>(eye.cy + uy * along);
        m_display->fillCircle(px, py, radius, COLOR_BLACK);
    }
}

void FaceAnimation::drawListeningBars(float amount) {
    // Two short black bars growing downward in the white chin area
    int16_t bar_len = static_cast<int16_t>(8.0f * amount);
    if (bar_len < 1) return;

    int16_t bar_y = FACE_CENTER_Y + 42;
    for (int8_t side = -1; side <= 1; side += 2) {
        int16_t x = FACE_CENTER_X + side * 14;
        m_display->fillRect(x - 2, bar_y, 4, bar_len, COLOR_BLACK);
    }
}

void FaceAnimation::drawSpeakingWave(float amount) {
    // Small black equalizer ticks in the white chin area (straight bars,
    // never a smile or a mouth curve)
    static const int8_t bar_dx[5] = {-12, -6, 0, 6, 12};
    static const int8_t bar_h[5] = {6, 8, 10, 8, 6};

    int16_t bar_y = FACE_CENTER_Y + 42;
    for (uint8_t i = 0; i < 5; ++i) {
        int16_t bar_len = static_cast<int16_t>(bar_h[i] * amount + 0.5f);
        if (bar_len < 1) continue;
        m_display->fillRect(FACE_CENTER_X + bar_dx[i] - 2, bar_y,
                            4, bar_len, COLOR_BLACK);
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
    // All face coordinates/sizes are non-negative, so +0.5 rounds correctly
    return static_cast<int16_t>(a + (b - a) * t + 0.5f);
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
