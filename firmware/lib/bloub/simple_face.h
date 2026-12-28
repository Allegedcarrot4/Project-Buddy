#ifndef SIMPLE_FACE_H
#define SIMPLE_FACE_H

#include <Arduino.h>
#include <stddef.h>
#include <stdint.h>

#include "bloub_types.h"
#include "display_manager.h"

/**
 * SimpleFace - Lightweight monochrome robot face renderer using pre-rendered
 * frames from SPIFFS/LittleFS.
 *
 * Reads 1-bit Bayer-dithered frames from SPIFFS and pushes them to the
 * DisplayManager framebuffer at a configurable frame rate. Supports legacy
 * Project-Buddy face states with blink, gaze drift, and auto-return timers.
 *
 * Frame format: 1-bit Bayer-dithered, 320×172 = 6,880 bytes per frame.
 * Files stored as: /face_assets/<expression>/frame_NNN.bin
 *
 * Frame storage: ~6.9 KB per frame. 16 expressions × 52 frames × 6,880 B
 * = ~5.7 MB total, fits easily in ESP32-S3 flash.
 */
class SimpleFace {
public:
    explicit SimpleFace(DisplayManager* display);
    ~SimpleFace();

    SimpleFace(const SimpleFace&) = delete;
    SimpleFace& operator=(const SimpleFace&) = delete;

    /** Initialize SPIFFS and load the default idle frame. */
    bool begin();

    /** Advance blink/gaze/auto-return timers and render next frame if due. */
    void update(double now);

    /** Render the current frame to the DisplayManager framebuffer. */
    void renderAt(double now);

    /** Select one of the 13 legacy states using the mapping documented above. */
    void setState(FaceState state);

    /** Select any Bloub expression ID (loads corresponding frames). */
    void setExpression(bloub::ExpressionId expr);

    /** Hold the eyes closed (or release) using Bloub's blink lid curve. */
    void setBlinkHold(bool hold, double now);

    /** Apply an absolute Bloub look target. */
    void setLook(double yaw, double pitch, double mix, double now);
    void clearLook(double now);

    // ---------- accessors ----------
    FaceState legacyState() const { return m_legacyState; }
    bloub::ExpressionId expression() const { return m_expr; }
    bool blinkHeld() const { return m_blinkHeld; }
    bool lookActive() const { return m_lookActive; }
    bool autoReturnPending() const { return m_autoReturnPending; }

private:
    DisplayManager* m_display;

    FaceState m_legacyState = FaceState::IDLE;
    bloub::ExpressionId m_expr = bloub::ExpressionId::Neutre;

    // Frame playback state
    int m_currentFrame = 0;
    int m_frameCount = 0;
    uint32_t m_framePeriodMs = 66;   // ~15 FPS
    uint32_t m_lastFrameMs = 0;
    uint16_t* m_frameBuffer = nullptr;  // Cached current frame in PSRAM

    // Blink
    double m_blinkLid = 1.0;      // 1.0 = open, 0.0 = closed
    double m_blinkPhase = -10.0;  // time when current blink started
    double m_blinkInterval = 3.0; // seconds between blinks
    bool m_blinkHeld = false;
    double m_blinkHoldLid = 1.0;
    double m_blinkHoldAt = -10.0;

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

    void loadFrame(int index);
    void loadFrameAtPath(const char* path);
    void drawEye(double cx, double cy, double w, double h, double lid,
                 double tilt);
    void fillPill(uint16_t cx, uint16_t cy, uint16_t w, uint16_t h,
                  uint16_t color);
    void fillCircle(uint16_t cx, uint16_t cy, uint16_t r, uint16_t color);

    static constexpr double kFaceRadiusPx = 70.0;
    static constexpr double kFaceCenterX = 160.0;
    static constexpr double kFaceCenterY = 86.0;
    static constexpr double kEyeSep = 0.53;   // fraction of face radius
    static constexpr double kEyeClosedHeight = 0.057;  // fraction of face radius
};

#endif // SIMPLE_FACE_H