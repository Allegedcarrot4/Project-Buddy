#ifndef FACE_ANIMATION_H
#define FACE_ANIMATION_H

#include <Arduino.h>
#include "display_manager.h"

/**
 * FaceState - Animation states for the white-circle face
 * One big white circle face on black with two upright black pill eyes:
 * blinking, winking, dizzy states.
 * Pure black and white only. No mouth in any state, never smiles.
 */
enum class FaceState : uint8_t {
    IDLE,          // Normal idle with blinking and looking around
    BLINK,         // Both eyes closed (blink)
    WINK_LEFT,     // Left eye winks, right eye open
    WINK_RIGHT,    // Right eye winks, left eye open
    DIZZY,         // Eyes spinning (dizzy state)
    LOOK_LEFT,     // Eyes looking left
    LOOK_RIGHT,    // Eyes looking right
    LOOK_UP,       // Eyes looking up
    LOOK_DOWN,     // Eyes looking down
    LISTENING,     // Attentive listening state
    THINKING,      // Processing/thinking state
    SPEAKING,      // Speaking state
    ERROR          // Error state
};

/**
 * FaceAnimation - Renders and animates the white-circle face
 * Strictly monochrome: black (#000000) and white (#FFFFFF) only
 * No mouth in any state - the face is only the white circle and two eyes
 *
 * One large upright white circle (the face) bleeding slightly off the top
 * and bottom of the 320x172 screen, with two identical upright black pill
 * eyes cut out of it: straight, level, symmetric, and sized/spaced with the
 * Grok Bot white-circle icon's eye-to-face ratios.
 *
 * Every state computes an EyePose per eye. Switching states is seamless:
 *  - The switch snapshots the pose that is actually on screen and morphs
 *    from it to the new target over TRANSITION_MS with an ease-in-out
 *    curve (zero velocity at both ends), so there is never a jump - even
 *    when a switch interrupts a running transition.
 *  - States whose targets move on their own (DIZZY orbit, blinks, winks,
 *    idle gaze, listening/thinking/speaking motion) are blended the same
 *    way, and their motion ramps in smoothly.
 *  - Idle gaze glides to each new random look target instead of jumping.
 */
class FaceAnimation {
public:
    FaceAnimation(DisplayManager* display);

    ~FaceAnimation();

    void setState(FaceState state);

    void update();

    void render();

private:
    /**
     * EyePose - everything about one eye that can be animated.
     * w: width of the upright pill
     * h: height of the upright pill (slightly squashed while dizzy)
     * lid: 0.0 = fully open, 1.0 = fully closed (flattened into a thin
     *      horizontal bar EYE_CLOSED_HEIGHT tall)
     */
    struct EyePose {
        int16_t cx, cy;  // eye center
        int16_t w, h;    // w = width, h = height of the upright pill
        float lid;       // 0 open .. 1 closed
    };

    DisplayManager* m_display;
    FaceState m_current_state;
    FaceState m_previous_state;

    // State timing (start of the current state, drives state motion)
    uint32_t m_state_start_ms;

    // Blink timing
    uint32_t m_last_blink_ms;
    uint32_t m_blink_interval_ms;
    bool m_blink_double;       // Whether current blink is a double-blink
    uint32_t m_blink_phase_ms; // Phase within blink cycle

    // Look timing
    uint32_t m_last_look_ms;
    uint32_t m_look_interval_ms;

    // Idle gaze offset, eased from (from) to (to) over GAZE_MOVE_MS so the
    // eyes glide to a new random look target instead of teleporting
    float m_gaze_from_x;
    float m_gaze_from_y;
    float m_gaze_to_x;
    float m_gaze_to_y;
    uint32_t m_gaze_start_ms;

    // Wink timing
    uint32_t m_wink_start_ms;
    uint8_t m_wink_side;       // 0 = left, 1 = right

    // Dizzy timing
    uint32_t m_dizzy_start_ms;

    // Expression-switch transition
    EyePose m_from_L, m_from_R;    // poses captured when the switch started
    EyePose m_drawn_L, m_drawn_R;  // poses actually drawn on the last frame
    uint32_t m_transition_start_ms;
    bool m_transition_active;

    // Face geometry for the 320x172 landscape display
    // White face circle: radius > half the screen height, so it bleeds off
    // the top and bottom edges evenly.
    static constexpr int16_t FACE_CIRCLE_R = 70;
    // Two identical upright black pill eyes cut out of the circle: straight,
    // level, and symmetric about the face center, sized and spaced with the
    // Grok Bot white-circle app icon's eye-to-face ratios (R = face radius):
    //   height  56 ~= 0.57 R  (icon eyes: 0.55-0.57 R)
    //   width   22 ~= 0.22 R  (icon eyes: 0.18 R thin / 0.26 R thick; 22 is
    //                          their average, used for both straight eyes)
    //   spacing 52 ~= 0.53 R  (icon eye centers: 0.52-0.53 R)
    //   clear gap = spacing - width = 30 ~= 0.31 R (icon gap: 0.305-0.315 R)
    static constexpr int16_t EYE_SEP = 52;               // center-to-center
    static constexpr int16_t EYE_THICKNESS = 22;         // fully open width
    static constexpr int16_t EYE_LENGTH = 56;            // fully open height
    static constexpr int16_t EYE_CLOSED_HEIGHT = 4;      // lid fully closed

    static constexpr int16_t BLINK_DURATION_MS = 170;
    static constexpr int16_t BLINK_INTERVAL_MIN_MS = 1800;
    static constexpr int16_t BLINK_INTERVAL_MAX_MS = 6000;
    static constexpr int16_t WINK_DURATION_MS = 1100;
    static constexpr int16_t DIZZY_DURATION_MS = 3000;
    static constexpr int16_t LOOK_INTERVAL_MS = 3000;
    static constexpr int16_t TRANSITION_MS = 260;      // expression switch duration
    static constexpr int16_t GAZE_MOVE_MS = 420;       // idle gaze glide duration
    static constexpr int16_t DIZZY_SPIN_RAMP_MS = 360; // dizzy orbit spin-up

    // Target pose for the current state (no drawing, no side effects)
    void computeTarget(EyePose& left, EyePose& right);
    void computeIdle(EyePose& left, EyePose& right);
    void computeBlink(EyePose& left, EyePose& right);
    void computeWinkLeft(EyePose& left, EyePose& right);
    void computeWinkRight(EyePose& left, EyePose& right);
    void computeDizzy(EyePose& left, EyePose& right);
    void computeLookLeft(EyePose& left, EyePose& right);
    void computeLookRight(EyePose& left, EyePose& right);
    void computeLookUp(EyePose& left, EyePose& right);
    void computeLookDown(EyePose& left, EyePose& right);
    void computeListening(EyePose& left, EyePose& right);
    void computeThinking(EyePose& left, EyePose& right);
    void computeSpeaking(EyePose& left, EyePose& right);
    void computeError(EyePose& left, EyePose& right);

    // Resting pose of each eye, shifted by (dx, dy) and given a lid value
    static EyePose leftEye(int16_t dx, int16_t dy, float lid);
    static EyePose rightEye(int16_t dx, int16_t dy, float lid);

    // Drawing helpers
    void drawFaceCircle();
    void drawEye(const EyePose& eye);

    // Math helpers
    static float smoothstep(float t);
    static float easeInOut(float t);
    static float lidCurve(uint32_t elapsed, uint32_t duration);
    static float lerpFloat(float a, float b, float t);
    static int16_t lerpInt(int16_t a, int16_t b, float t);
    static int16_t roundToInt(float v);
    static EyePose lerpPose(const EyePose& a, const EyePose& b, float t);
    static EyePose makePose(int16_t cx, int16_t cy, int16_t w, int16_t h, float lid);

    // Current eased idle gaze offset
    float gazeProgress(uint32_t now) const;
    int16_t currentGazeX(uint32_t now) const;
    int16_t currentGazeY(uint32_t now) const;

    uint32_t randomBlinkInterval();
};

#endif // FACE_ANIMATION_H
