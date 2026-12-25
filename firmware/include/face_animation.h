#ifndef FACE_ANIMATION_H
#define FACE_ANIMATION_H

#include <Arduino.h>
#include "display_manager.h"

/**
 * FaceState - Animation states for the white-circle face
 * One big white circle face on black with two upright black pill eyes:
 * blinking, winking, dizzy states.
 * Pure black and white only. Never smiles.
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
 * Never implements a smiling expression
 *
 * One large upright white circle (the face) bleeding slightly off the top
 * and bottom of the 320x172 screen, with two identical upright black pill
 * eyes cut out of it: straight, level, and symmetric about the center.
 *
 * Every state computes an EyePose per eye; when the state changes the
 * poses are smoothly morphed (position, size and lid) over
 * TRANSITION_MS so expressions switch with an animation instead of a
 * hard cut.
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

    // Blink timing
    uint32_t m_last_blink_ms;
    uint32_t m_blink_interval_ms;
    bool m_blink_double;       // Whether current blink is a double-blink
    uint32_t m_blink_phase_ms; // Phase within blink cycle

    // Look timing
    uint32_t m_last_look_ms;
    uint32_t m_look_interval_ms;
    int16_t m_eye_offset_x;
    int16_t m_eye_offset_y;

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
    float m_from_listen_amt;       // listening bars amount at switch time
    float m_from_speak_amt;        // speaking wave amount at switch time
    float m_drawn_listen_amt;      // listening bars amount drawn last frame
    float m_drawn_speak_amt;       // speaking wave amount drawn last frame

    // Face geometry for the 320x172 landscape display
    // White face circle: radius > half the screen height, so it bleeds off
    // the top and bottom edges evenly.
    static constexpr int16_t FACE_CIRCLE_R = 98;
    // Two identical upright black pill eyes cut out of the circle: straight,
    // level, and symmetric about the face center, but sized with the Grok Bot
    // app icon's eye-to-face ratio:
    //   height 76  ~= 0.78 R  (icon eyes: 0.77-0.79 R)
    //   width  30  ~= 0.31 R  (icon eyes: 0.25-0.36 R)
    //   spacing 64 ~= 0.65 R  (icon eye centers: 0.65 R apart)
    static constexpr int16_t EYE_SEP = 64;               // center-to-center
    static constexpr int16_t EYE_THICKNESS = 30;         // fully open width
    static constexpr int16_t EYE_LENGTH = 76;            // fully open height
    static constexpr int16_t EYE_CLOSED_HEIGHT = 5;      // lid fully closed

    static constexpr int16_t BLINK_DURATION_MS = 170;
    static constexpr int16_t BLINK_INTERVAL_MIN_MS = 1800;
    static constexpr int16_t BLINK_INTERVAL_MAX_MS = 6000;
    static constexpr int16_t WINK_DURATION_MS = 1100;
    static constexpr int16_t DIZZY_DURATION_MS = 3000;
    static constexpr int16_t LOOK_INTERVAL_MS = 3000;
    static constexpr int16_t TRANSITION_MS = 260;  // expression switch duration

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
    void drawListeningBars(float amount);
    void drawSpeakingWave(float amount);

    // Math helpers
    static float smoothstep(float t);
    static float lidCurve(uint32_t elapsed, uint32_t duration);
    static float lerpFloat(float a, float b, float t);
    static int16_t lerpInt(int16_t a, int16_t b, float t);
    static EyePose lerpPose(const EyePose& a, const EyePose& b, float t);
    static EyePose makePose(int16_t cx, int16_t cy, int16_t w, int16_t h, float lid);

    uint32_t randomBlinkInterval();
};

#endif // FACE_ANIMATION_H
