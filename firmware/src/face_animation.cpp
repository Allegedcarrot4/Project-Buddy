#include "face_animation.h"

// Face geometry for 320x172 landscape display
// Two large TALL vertical pill eyes (rounded top/bottom, straight sides)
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
    m_from_L = m_drawn_L = makePose(FACE_CENTER_X - PILL_EYE_SEP / 2,
                                    FACE_CENTER_Y + PILL_EYE_Y_OFFSET,
                                    PILL_EYE_W, PILL_EYE_H, 0.0f);
    m_from_R = m_drawn_R = makePose(FACE_CENTER_X + PILL_EYE_SEP / 2,
                                    FACE_CENTER_Y + PILL_EYE_Y_OFFSET,
                                    PILL_EYE_W, PILL_EYE_H, 0.0f);
}

FaceAnimation::~FaceAnimation() {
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

    m_display->clearScreen(COLOR_BLACK);

    drawEye(left);
    drawEye(right);
    if (listen_amt > 0.0f) drawListeningBars(left, listen_amt);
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

    // Compute blink lid value (0 = open, 1 = closed)
    float lid = 0.0f;
    if (now - m_blink_phase_ms < BLINK_DURATION_MS) {
        // Blink curve: close fast, open slower
        uint32_t d = now - m_blink_phase_ms;
        if (d < BLINK_DURATION_MS / 2) {
            // Closing phase
            float t = static_cast<float>(d) / (BLINK_DURATION_MS / 2);
            lid = smoothstep(t);
        } else {
            // Opening phase
            float t = static_cast<float>(d - BLINK_DURATION_MS / 2) / (BLINK_DURATION_MS / 2);
            lid = 1.0f - smoothstep(t);
        }
    }

    int16_t eye_y = FACE_CENTER_Y + PILL_EYE_Y_OFFSET + m_eye_offset_y;
    left = makePose(FACE_CENTER_X - PILL_EYE_SEP / 2 + m_eye_offset_x,
                    eye_y, PILL_EYE_W, PILL_EYE_H, lid);
    right = makePose(FACE_CENTER_X + PILL_EYE_SEP / 2 + m_eye_offset_x,
                     eye_y, PILL_EYE_W, PILL_EYE_H, lid);
}

void FaceAnimation::computeBlink(EyePose& left, EyePose& right) {
    // Both eyes fully closed (lid 1.0 draws as a thin horizontal line)
    int16_t eye_y = FACE_CENTER_Y + PILL_EYE_Y_OFFSET;
    left = makePose(FACE_CENTER_X - PILL_EYE_SEP / 2, eye_y,
                    PILL_EYE_W, PILL_EYE_H, 1.0f);
    right = makePose(FACE_CENTER_X + PILL_EYE_SEP / 2, eye_y,
                     PILL_EYE_W, PILL_EYE_H, 1.0f);
}

void FaceAnimation::computeWinkLeft(EyePose& left, EyePose& right) {
    uint32_t elapsed = millis() - m_wink_start_ms;

    // Wink curve: close then open
    float lid = 0.0f;
    if (elapsed < WINK_DURATION_MS / 2) {
        float t = static_cast<float>(elapsed) / (WINK_DURATION_MS / 2);
        lid = smoothstep(t);
    } else {
        float t = static_cast<float>(elapsed - WINK_DURATION_MS / 2) / (WINK_DURATION_MS / 2);
        lid = 1.0f - smoothstep(t);
    }

    int16_t eye_y = FACE_CENTER_Y + PILL_EYE_Y_OFFSET;
    left = makePose(FACE_CENTER_X - PILL_EYE_SEP / 2, eye_y,
                    PILL_EYE_W, PILL_EYE_H, lid);
    right = makePose(FACE_CENTER_X + PILL_EYE_SEP / 2, eye_y,
                     PILL_EYE_W, PILL_EYE_H, 0.0f);
}

void FaceAnimation::computeWinkRight(EyePose& left, EyePose& right) {
    uint32_t elapsed = millis() - m_wink_start_ms;

    float lid = 0.0f;
    if (elapsed < WINK_DURATION_MS / 2) {
        float t = static_cast<float>(elapsed) / (WINK_DURATION_MS / 2);
        lid = smoothstep(t);
    } else {
        float t = static_cast<float>(elapsed - WINK_DURATION_MS / 2) / (WINK_DURATION_MS / 2);
        lid = 1.0f - smoothstep(t);
    }

    int16_t eye_y = FACE_CENTER_Y + PILL_EYE_Y_OFFSET;
    left = makePose(FACE_CENTER_X - PILL_EYE_SEP / 2, eye_y,
                    PILL_EYE_W, PILL_EYE_H, 0.0f);
    right = makePose(FACE_CENTER_X + PILL_EYE_SEP / 2, eye_y,
                     PILL_EYE_W, PILL_EYE_H, lid);
}

void FaceAnimation::computeDizzy(EyePose& left, EyePose& right) {
    uint32_t elapsed = millis() - m_dizzy_start_ms;

    // Eyes spin in opposite directions
    float angle = static_cast<float>(elapsed) * 0.013f; // radians per ms
    int16_t spin_r = 8; // how far the eyes spin from center

    int16_t left_eye_x = FACE_CENTER_X - PILL_EYE_SEP / 2;
    int16_t right_eye_x = FACE_CENTER_X + PILL_EYE_SEP / 2;
    int16_t eye_y = FACE_CENTER_Y + PILL_EYE_Y_OFFSET;

    int16_t lx = left_eye_x + static_cast<int16_t>(cosf(angle) * spin_r);
    int16_t ly = eye_y + static_cast<int16_t>(sinf(angle) * spin_r);
    int16_t rx = right_eye_x + static_cast<int16_t>(cosf(angle + PI) * spin_r);
    int16_t ry = eye_y + static_cast<int16_t>(sinf(angle + PI) * spin_r);

    // Slight squash while dizzy
    float squash = 0.85f + 0.15f * sinf(static_cast<float>(elapsed) * 0.005f);
    int16_t squashed_h = static_cast<int16_t>(PILL_EYE_H * squash);

    left = makePose(lx, ly, PILL_EYE_W, squashed_h, 0.0f);
    right = makePose(rx, ry, PILL_EYE_W, squashed_h, 0.0f);
}

void FaceAnimation::computeLookLeft(EyePose& left, EyePose& right) {
    int16_t eye_y = FACE_CENTER_Y + PILL_EYE_Y_OFFSET;
    left = makePose(FACE_CENTER_X - PILL_EYE_SEP / 2 - 10, eye_y,
                    PILL_EYE_W, PILL_EYE_H, 0.0f);
    right = makePose(FACE_CENTER_X + PILL_EYE_SEP / 2 - 10, eye_y,
                     PILL_EYE_W, PILL_EYE_H, 0.0f);
}

void FaceAnimation::computeLookRight(EyePose& left, EyePose& right) {
    int16_t eye_y = FACE_CENTER_Y + PILL_EYE_Y_OFFSET;
    left = makePose(FACE_CENTER_X - PILL_EYE_SEP / 2 + 10, eye_y,
                    PILL_EYE_W, PILL_EYE_H, 0.0f);
    right = makePose(FACE_CENTER_X + PILL_EYE_SEP / 2 + 10, eye_y,
                     PILL_EYE_W, PILL_EYE_H, 0.0f);
}

void FaceAnimation::computeLookUp(EyePose& left, EyePose& right) {
    int16_t eye_y = FACE_CENTER_Y + PILL_EYE_Y_OFFSET - 6;
    left = makePose(FACE_CENTER_X - PILL_EYE_SEP / 2, eye_y,
                    PILL_EYE_W, PILL_EYE_H, 0.0f);
    right = makePose(FACE_CENTER_X + PILL_EYE_SEP / 2, eye_y,
                     PILL_EYE_W, PILL_EYE_H, 0.0f);
}

void FaceAnimation::computeLookDown(EyePose& left, EyePose& right) {
    int16_t eye_y = FACE_CENTER_Y + PILL_EYE_Y_OFFSET + 6;
    left = makePose(FACE_CENTER_X - PILL_EYE_SEP / 2, eye_y,
                    PILL_EYE_W, PILL_EYE_H, 0.0f);
    right = makePose(FACE_CENTER_X + PILL_EYE_SEP / 2, eye_y,
                     PILL_EYE_W, PILL_EYE_H, 0.0f);
}

void FaceAnimation::computeListening(EyePose& left, EyePose& right) {
    // Attentive eyes - fully open, focused forward
    int16_t eye_y = FACE_CENTER_Y + PILL_EYE_Y_OFFSET;
    left = makePose(FACE_CENTER_X - PILL_EYE_SEP / 2, eye_y,
                    PILL_EYE_W, PILL_EYE_H, 0.0f);
    right = makePose(FACE_CENTER_X + PILL_EYE_SEP / 2, eye_y,
                     PILL_EYE_W, PILL_EYE_H, 0.0f);
}

void FaceAnimation::computeThinking(EyePose& left, EyePose& right) {
    // Focused eyes with subtle gaze movement
    int16_t eye_y = FACE_CENTER_Y + PILL_EYE_Y_OFFSET + m_eye_offset_y;
    left = makePose(FACE_CENTER_X - PILL_EYE_SEP / 2 + m_eye_offset_x, eye_y,
                    PILL_EYE_W, PILL_EYE_H, 0.0f);
    right = makePose(FACE_CENTER_X + PILL_EYE_SEP / 2 + m_eye_offset_x, eye_y,
                     PILL_EYE_W, PILL_EYE_H, 0.0f);
}

void FaceAnimation::computeSpeaking(EyePose& left, EyePose& right) {
    // Expressive eyes, no mouth (never smile)
    int16_t eye_y = FACE_CENTER_Y + PILL_EYE_Y_OFFSET;
    left = makePose(FACE_CENTER_X - PILL_EYE_SEP / 2, eye_y,
                    PILL_EYE_W, PILL_EYE_H, 0.0f);
    right = makePose(FACE_CENTER_X + PILL_EYE_SEP / 2, eye_y,
                     PILL_EYE_W, PILL_EYE_H, 0.0f);
}

void FaceAnimation::computeError(EyePose& left, EyePose& right) {
    // Neutral but distinct - eyes narrowed slightly (horizontal slits)
    int16_t eye_y = FACE_CENTER_Y + PILL_EYE_Y_OFFSET;
    left = makePose(FACE_CENTER_X - PILL_EYE_SEP / 2, eye_y,
                    PILL_EYE_W, PILL_EYE_H, 0.8f);
    right = makePose(FACE_CENTER_X + PILL_EYE_SEP / 2, eye_y,
                     PILL_EYE_W, PILL_EYE_H, 0.8f);
}

// ---------------------------------------------------------------------------
// Drawing
// ---------------------------------------------------------------------------

void FaceAnimation::drawEye(const EyePose& eye) {
    drawPillEye(eye.cx, eye.cy, eye.w, eye.h, eye.lid, 0, 0, true);
}

void FaceAnimation::drawListeningBars(const EyePose& reference, float amount) {
    // Small vertical bars below the eyes; length grows with the transition
    int16_t bar_len = static_cast<int16_t>(8.0f * amount);
    if (bar_len < 1) return;

    int16_t indicator_y = reference.cy + reference.h / 2 + 10;
    m_display->drawLine(FACE_CENTER_X - 20, indicator_y,
                        FACE_CENTER_X - 20, indicator_y + bar_len, COLOR_WHITE);
    m_display->drawLine(FACE_CENTER_X + 20, indicator_y,
                        FACE_CENTER_X + 20, indicator_y + bar_len, COLOR_WHITE);
}

void FaceAnimation::drawSpeakingWave(float amount) {
    // Subtle audio wave indicator (vertical lines, not curved)
    int16_t bar_len = static_cast<int16_t>(6.0f * amount);
    if (bar_len < 1) return;

    int16_t wave_y = FACE_CENTER_Y + 40;
    for (int i = -8; i <= 8; i += 4) {
        m_display->drawLine(FACE_CENTER_X + i, wave_y,
                            FACE_CENTER_X + i, wave_y + bar_len, COLOR_WHITE);
    }
}

/**
 * Draw a single pill eye with straight sides and semicircular caps.
 *
 * @param cx, cy   Center of the eye
 * @param w, h     Full pill width and height (when fully open)
 * @param lid      Lid amount 0.0 (fully open) to 1.0 (fully closed)
 * @param offset_x, offset_y  Additional offset applied to the eye center
 * @param open     If false, eye is drawn as a thin horizontal line (fully closed)
 */
void FaceAnimation::drawPillEye(int16_t cx, int16_t cy, int16_t w, int16_t h,
                                float lid, int16_t offset_x, int16_t offset_y, bool open) {
    int16_t x = cx + offset_x;
    int16_t y = cy + offset_y;

    if (!open || lid >= 1.0f) {
        // Fully closed: thin horizontal line (never curved like a smile)
        m_display->drawLine(x - w / 2, y, x + w / 2, y, COLOR_WHITE);
        return;
    }

    if (lid <= 0.0f) {
        // Fully open: full pill with straight sides and rounded caps.
        // Radius = min(w,h)/2 -> semicircular caps on the SHORT axis:
        // tall pill (h > w) gets rounded top/bottom, wide pill gets rounded ends.
        int16_t r = (w < h) ? w / 2 : h / 2;
        m_display->fillRoundRect(x - w / 2, y - h / 2, w, h, r, COLOR_WHITE);
        return;
    }

    // Partially closed: flatten the pill vertically
    // lid 0..1 -> height goes from h down to ~2px line
    int16_t open_h = h;
    int16_t closed_h = 2; // thin line thickness when closed
    int16_t cur_h = open_h - static_cast<int16_t>((open_h - closed_h) * lid);
    if (cur_h < 2) cur_h = 2;

    // Keep the pill centered vertically as it flattens
    int16_t top = y - cur_h / 2;

    // Corner radius = half the SHORTER side, so caps stay semicircular
    // (tall pill -> rounded top/bottom; flattened pill -> rounded ends)
    int16_t cur_r = (w < cur_h) ? w / 2 : cur_h / 2;

    m_display->fillRoundRect(x - w / 2, top, w, cur_h, cur_r, COLOR_WHITE);
}

// ---------------------------------------------------------------------------
// Math helpers
// ---------------------------------------------------------------------------

float FaceAnimation::smoothstep(float t) {
    if (t < 0.0f) t = 0.0f;
    if (t > 1.0f) t = 1.0f;
    return t * t * (3.0f - 2.0f * t);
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
