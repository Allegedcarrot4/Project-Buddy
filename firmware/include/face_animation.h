#ifndef FACE_ANIMATION_H
#define FACE_ANIMATION_H

#include <Arduino.h>
#include <stddef.h>
#include <stdint.h>

#include "bloub_types.h"
#include "display_manager.h"

namespace bloub {
class BotEngine;
class Rasterizer;
}

class SimpleFace;

/**
 * FaceState - legacy Project-Buddy face states.
 *
 * Each legacy state maps onto Bloub's Circle catalogue (state + expression +
 * optional horizontal mirror/look/blink hold):
 *   IDLE        -> idle + neutre
 *   BLINK       -> idle with the eyes held closed by Bloub's own blink lid
 *   WINK_RIGHT  -> Bloub wink (closed eye on the viewer's right)
 *   WINK_LEFT   -> horizontal mirror of Bloub wink
 *   DIZZY       -> orbit
 *   LOOK_*      -> idle + absolute Bloub look target
 *   LISTENING   -> idle + attentif
 *   THINKING    -> thinking
 *   SPEAKING    -> idle + heureux
 *   ERROR       -> alert
 *
 * WINK_LEFT/WINK_RIGHT return to IDLE after 1.6 s and DIZZY after 3.4 s; all
 * other legacy states are held until the next state command. Converting a
 * legacy state always clears a previous LOOK_* target and releases a held
 * blink unless the new state is BLINK; IDLE/LISTENING/SPEAKING also select
 * their mapped expression. Other legacy presets leave the current Bloub
 * expression alone (Bloub states without a base face ignore it anyway).
 */
enum class FaceState : uint8_t {
    IDLE,
    BLINK,
    WINK_LEFT,
    WINK_RIGHT,
    DIZZY,
    LOOK_LEFT,
    LOOK_RIGHT,
    LOOK_UP,
    LOOK_DOWN,
    LISTENING,
    THINKING,
    SPEAKING,
    ERROR
};

/**
 * FaceAnimation - Bloub Circle robot face for the 320x172 monochrome display.
 *
 * Owns a portable Bloub BotEngine and monochrome coverage rasteriser. The
 * engine/rasteriser objects and their PSRAM scratch buffers are heap-allocated
 * (never placed on the ESP32 task stack):
 *   accum   320*172       =  55,040 bytes  (coverage accumulator)
 *   scratch 320*172       =  55,040 bytes  (body/eye mask)
 *   subMask 320*172*64    = 3,522,560 bytes (8x8 arc union sub-samples)
 * The RGB565 output goes straight into DisplayManager's PSRAM framebuffer;
 * call DisplayManager::flush() after update()/render() to present the frame.
 *
 * Output is strictly monochrome white (#FFFFFF) on black (#000000): Bloub's
 * colored decor becomes white, and partial alpha is represented by ordered
 * 8x8 Bayer dithering. Body radius is R=70 px centred at (160,86).
 */
class FaceAnimation {
public:
    explicit FaceAnimation(DisplayManager* display);
    ~FaceAnimation();

    FaceAnimation(const FaceAnimation&) = delete;
    FaceAnimation& operator=(const FaceAnimation&) = delete;

    /** Allocates engine/buffers and renders the first idle frame. Safe to call twice. */
    bool begin();

    /** Select one of the 13 legacy states using the mapping documented above. */
    void setState(FaceState state);

    /** Advances legacy auto-return timers and renders one frame at millis(). */
    void update();

    /** Renders one frame at millis() without advancing auto-return timers. */
    void render();

    /** Select any of Bloub's 15 catalog states (including the hidden `swirl`). */
    void setBloubState(bloub::StateId state, bool mirror = false);

    /** Select any of Bloub's 16 expressions. Applies visibly in base-face states. */
    void setExpression(bloub::ExpressionId expression);

    /**
     * Enable/disable the default Bloub catalog cycle: auto-cycles through all
     * 14 catalog states with Bloub's measured clampDuration timing, looping
     * continuously. Disabled by default; a manual setState() or setBloubState()
     * call suspends the cycle until re-enabled.
     */
    void setCycleEnabled(bool enabled);

    /** True when the default catalog cycle is running. */
    bool cycleEnabled() const { return m_cycleEnabled; }

    /** Enable/disable the lightweight software renderer for legacy states.
     * When enabled, the lightweight Bloub-free SimpleFace renderer is used
     * instead of the full Bloub engine + rasterizer, saving ~3.5 MB PSRAM
     * and significant CPU. Hidden catalog states (orbit, burst, comet, swirl)
     * are not available in simple mode.
     */
    void setSimpleMode(bool enabled);

    /** True when the lightweight simple face renderer is active. */
    bool simpleModeEnabled() const { return m_useSimpleFace; }

    /**
     * Applies one console command line (same vocabulary as the serial console
     * and laptop simulator): a legacy/Bloub state name, an expression name, or
     * `STATE <name>` / `EXPR <name>`. Case-insensitive. Returns false when the
     * line is not a valid state/expression command; HELP/STATUS are handled by
     * the caller.
     */
    bool applyCommand(const char* command);

    bool ready() const { return m_ready; }

    FaceState legacyState() const { return m_legacyState; }
    bloub::StateId bloubState() const;
    bloub::ExpressionId expression() const;
    const char* currentStateName() const;
    bool usingLegacyState() const { return m_usingLegacyPreset; }
    bool lookActive() const { return m_lookActive; }
    bool blinkHeld() const;
    bool autoReturnPending() const { return m_autoReturnPending; }

    // Returns the recommended frame period in milliseconds based on current
    // animation state. 16 ms (60 FPS) during morphs/blinks/orbit, 100 ms
    // (10 FPS) for static held states. Call each loop iteration to pace
    // rendering and save CPU/battery.
    uint32_t frameRateHintMs(double now) const;

    static const char* legacyStateName(FaceState state);
    static bool legacyStateFromName(const char* name, FaceState& out);

private:
    void applyLegacyState(FaceState state, double now);
    void renderAt(double now);
    double clockSeconds();
    void releaseResources();

    DisplayManager* m_display;
    bloub::BotEngine* m_engine;
    bloub::Rasterizer* m_rasterizer;
    SimpleFace* m_simpleFace;

    void* m_engineMem;
    void* m_rasterMem;
    uint8_t* m_accum;
    uint8_t* m_scratch;
    uint8_t* m_subMask;

    bool m_engineMemCaps;
    bool m_rasterMemCaps;
    bool m_accumCaps;
    bool m_scratchCaps;
    bool m_subMaskCaps;
    bool m_ready;

    int m_rasterWidth;
    int m_rasterHeight;

    uint32_t m_lastClockMs;
    uint64_t m_clockRollovers;

    FaceState m_legacyState;
    bool m_usingLegacyPreset;
    bool m_lookActive;
    bool m_autoReturnPending;
    double m_autoReturnStartSec;
    double m_autoReturnDurationSec;

    // Default catalog cycle (Bloub's measured 14-state loop).
    bool m_cycleEnabled;
    int m_cycleBlockIndex;
    double m_cycleBlockStartSec;

    // Lightweight face renderer for legacy states (avoids Bloub engine cost).
    bool m_useSimpleFace;

    void advanceCycle(double now);

    // Lazily allocate the full Bloub engine/rasterizer when catalog states
    // are needed. Called from setBloubState().
    void ensureEngineAllocated(double now);

#endif // FACE_ANIMATION_H
