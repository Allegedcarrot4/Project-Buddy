#ifndef SIMPLE_FACE_H
#define SIMPLE_FACE_H

#include <Arduino.h>
#include <stddef.h>
#include <stdint.h>

#include "bloub_types.h"
#include "display_manager.h"

/**
 * SimpleFace - Lightweight monochrome robot face for the ESP32-S3.
 *
 * Renders a white circle body with pill eyes using only PSRAM framebuffer
 * writes (no coverage accumulator, no sub-sampling, no arc rasterizer).
 * Optimized for 25-60 FPS on ESP32-S3 @ 240 MHz with plenty of CPU headroom
 * for Wi-Fi, I2S audio, and touch input.
 *
 * Supported states (mapped from legacy FaceState):
 *   IDLE        -> white circle, neutre eyes, natural blinking + gaze drift
 *   BLINK       -> eyes held closed
 *   WINK_LEFT   -> left eye winks (auto-returns to IDLE after 1.6 s)
 *   WINK_RIGHT  -> right eye winks (auto-returns to IDLE after 1.6 s)
 *   DIZZY       -> simplified orbit (slow spin, returns to IDLE after 3.4 s)
 *   LOOK_*      -> idle + absolute look target
 *   LISTENING   -> idle + attentif expression
 *   THINKING    -> thinking expression (narrowed, drifting gaze)
 *   SPEAKING    -> idle + heureux expression
 *   ERROR       -> alert expression (narrowed eyes)
 *
 * No arcs, no dots, no complex silhouettes, no sub-sampling. Pure white
 * circle + black pill eyes on black background.
 */
class SimpleFace {
public:
    SimpleFace(DisplayManager* display);
    ~SimpleFace();

    SimpleFace(const SimpleFace&) = delete;
    SimpleFace& operator=(const SimpleFace&) = delete;

    /** Allocates nothing on heap; uses DisplayManager framebuffer directly. */
    bool begin();

    /** Advances blink/look/gaze timers and renders one frame at millis(). */
    void update(double now);

    /** Renders one frame at millis() without advancing timers. */
    void render();

    /** Select one of the 13 legacy states using the mapping documented above. */
    void setState(FaceState state);

    /** Select any Bloub expression ID. */
    void setExpression(bloub::ExpressionId expr);

    /** Hold the eyes closed (or release) using Bloub's blink lid curve. */
    void setBlinkHold(bool hold, double now);

    /** Apply an absolute Bloub look target (mix=1 overrides pose direction). */
    void setLook(double yaw, double pitch, double mix, double now);
    void clearLook(double now);

    // ---------- accessors ----------
    FaceState legacyState() const { return m_legacyState; }
    bloub::ExpressionId expression() const { return m_expr; }
    bool blinkHeld() const { return m_blinkHeld; }
    bool lookActive() const { return m_lookActive; }
    bool autoReturnPending() const { return m_autoReturnPending; }

private:
    // ---------- rendering ----------
    void renderFace(double now);
    void drawBody();
    void drawEye(double cx, double cy, double w, double h, double lid, double tilt);
    void fillPill(double cx, double cy, double w, double h, uint16_t color);
    void fillCircle(uint16_t cx, uint16_t cy, uint16_t r, uint16_t color);

    // ---------- animation ----------
    void updateBlink(double now);
    void updateGaze(double now);
    void updateExpressionGeometry();

    // ---------- state ----------
    DisplayManager* m_display;

    FaceState m_legacyState = FaceState::IDLE;
    bloub::ExpressionId m_expr = bloub::ExpressionId::Neutre;

    // Blink
    double m_blinkLid = 1.0;      // 1.0 = open, 0.0 = closed
    double m_blinkPhase = -10.0;  // time when current blink started
    double m_blinkInterval = 3.0; // seconds between blinks
    double m_blinkHoldLid = 1.0;
    double m_blinkHoldAt = -10.0;
    bool m_blinkHeld = false;

    // Look target
    double m_lookYaw = 0.0;
    double m_lookPitch = 0.0;
    double m_lookMix = 0.0;
    double m_lookAt = -10.0;
    double m_lookMorph = 0.24;
    bool m_lookActive = false;

    // Idle gaze drift
    double m_gazeFromYaw = 0.0;
    double m_gazeFromPitch = 0.0;
    double m_gazeToYaw = 0.0;
    double m_gazeToPitch = 0.0;
    double m_gazeStart = 0.0;
    double m_gazeInterval = 3.0;

    // Auto-return timers
    bool m_autoReturnPending = false;
    double m_autoReturnStartSec = 0.0;
    double m_autoReturnDurationSec = 0.0;

    // Eye geometry (in units of face radius)
    double m_eyeW = 0.186;
    double m_eyeH = 0.412;
    double m_eyeTiltL = 0.0;
    double m_eyeTiltR = 0.0;

    // Face geometry
    static constexpr double kFaceRadiusPx = 70.0;
    static constexpr double kFaceCenterX = 160.0;
    static constexpr double kFaceCenterY = 86.0;
    static constexpr double kEyeSep = 0.53;   // fraction of face radius
    static constexpr double kEyeClosedHeight = 0.057; // fraction of face radius
};

#endif // SIMPLE_FACE_H