#ifndef FACE_ANIMATION_H
#define FACE_ANIMATION_H

#include <Arduino.h>
#include "display_manager.h"

/**
 * FaceState - Animation states for the Grok Bot-style face
 * One big white circle face on black with two black slanted pill eyes:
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
 * FaceAnimation - Renders and animates the Grok Bot-style face
 * Strictly monochrome: black (#000000) and white (#FFFFFF) only
 * Never implements a smiling expression
 *
 * One large white circle (the face) bleeding slightly off the top and
 * bottom of the 320x172 screen, with two black slanted pill eyes cut out
 * of it: thicker left eye, slimmer right eye, both tilted "\" like the
 * Grok Bot app icon.
 *
 * Every state computes an EyePose per eye; when the state changes the
 * poses are smoothly morphed (position, thickness and lid) over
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
     * w: thickness of the pill (minor axis, shrinks to a line on blink)
     * h: length of the pill along its tilted major axis
     * lid: 0.0 = fully open, 1.0 = fully closed (drawn as a thin slanted line)
     */
    struct EyePose {
        int16_t cx, cy;  // eye center
        int16_t w, h;    // w = thickness (minor), h = length (major)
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
    // the top and bottom edges like the Grok Bot icon.
    static constexpr int16_t FACE_CIRCLE_R = 98;
    // Black pill eyes, slanted 35 deg from vertical (top-left to bottom-right).
    // The viewer's left eye is thicker and sits at face-center height; the
    // right eye is slimmer and higher, the way the Grok Bot eyes sit.
    static constexpr int16_t EYE_LEFT_OFFSET_X = -20;   // from face center
    static constexpr int16_t EYE_LEFT_OFFSET_Y = 0;
    static constexpr int16_t EYE_RIGHT_OFFSET_X = 49;
    static constexpr int16_t EYE_RIGHT_OFFSET_Y = -31;
    static constexpr int16_t EYE_LEFT_THICKNESS = 35;   // fully open thickness
    static constexpr int16_t EYE_RIGHT_THICKNESS = 24;
    static constexpr int16_t EYE_LENGTH = 76;           // along tilted axis
    static constexpr int16_t EYE_CLOSED_THICKNESS = 4;  // lid fully closed
    static constexpr float EYE_TILT_DEG = 35.0f;        // from vertical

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
