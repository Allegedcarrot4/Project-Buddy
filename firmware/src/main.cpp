/**
 * Pocket-Sized AI Companion Robot - Main Firmware
 * Board: Waveshare ESP32-S3-Touch-LCD-1.47
 * Display: 320 x 172 touchscreen (landscape; panel is 172x320 portrait
 *          natively with col_offset=34, rotated at init time)
 *
 * Face: Bloub's Circle robot face, ported to portable C++ and rasterised to
 * strict monochrome on the 320x172 display. Legacy Project-Buddy states map
 * onto Bloub's Circle catalogue (state + expression + optional mirror/look):
 *   IDLE        -> idle + neutre
 *   BLINK       -> idle with eyes held closed (Bloub's blink lid)
 *   WINK_RIGHT  -> Bloub wink
 *   WINK_LEFT   -> mirrored Bloub wink (auto-return to IDLE after 1.6 s)
 *   DIZZY       -> orbit (auto-return to IDLE after 3.4 s)
 *   LOOK_*      -> idle + absolute Bloub look target
 *   LISTENING   -> idle + attentif
 *   THINKING    -> thinking
 *   SPEAKING    -> idle + heureux
 *   ERROR       -> alert
 *
 * Serial console accepts legacy state names, Bloub state/expression names,
 * `STATE <name>` / `EXPR <name>`, `CYCLE ON` / `CYCLE OFF`, `HELP`, `STATUS`.
 */

#include <Arduino.h>
#include <lvgl.h>
#include <Adafruit_GFX.h>
#include <Arduino_GFX.h>

#include "app_state.h"
#include "display_manager.h"
#include "face_animation.h"
#include "touch_manager.h"

// Display dimensions (landscape orientation)
static constexpr uint16_t DISPLAY_WIDTH = 320;
static constexpr uint16_t DISPLAY_HEIGHT = 172;

// Display pins - Verified against Waveshare ESP32-S3-Touch-LCD-1.47 schematic
static constexpr int8_t TFT_CS    = GPIO_NUM_21;  // LCD_CS
static constexpr int8_t TFT_DC    = GPIO_NUM_45;  // LCD_DC
static constexpr int8_t TFT_RST   = GPIO_NUM_40;  // LCD_RST
static constexpr int8_t TFT_MOSI  = GPIO_NUM_39;  // LCD_DIN
static constexpr int8_t TFT_SCLK  = GPIO_NUM_38;  // LCD_CLK
static constexpr int8_t TFT_BL    = GPIO_NUM_46;  // LCD_BL

// Touch controller pins - Verified against Waveshare schematic
static constexpr int8_t TOUCH_INT = GPIO_NUM_48;  // TP_INT
static constexpr int8_t TOUCH_RST = GPIO_NUM_47;  // TP_RST
// I2C for AXS5106L: SDA=GPIO42 (TP_SDA), SCL=GPIO41 (TP_SCL)

// Frame pacing: target ~60 FPS (~16 ms per frame), non-blocking.
static constexpr uint32_t kFramePeriodMs = 16;

// Global managers
DisplayManager* g_display = nullptr;
TouchManager* g_touch = nullptr;
FaceAnimation* g_face = nullptr;
AppState* g_app_state = nullptr;

uint32_t g_lastFrameMs = 0;
char g_serialBuf[64];
size_t g_serialLen = 0;

// Map AppState::SystemMode onto the matching legacy face state.
static void mapSystemModeToFace() {
    if (!g_face || !g_app_state) return;
    switch (g_app_state->getMode()) {
        case AppState::SystemMode::INITIALIZING:
        case AppState::SystemMode::IDLE:
            g_face->setState(FaceState::IDLE);
            break;
        case AppState::SystemMode::LISTENING:
            g_face->setState(FaceState::LISTENING);
            break;
        case AppState::SystemMode::THINKING:
            g_face->setState(FaceState::THINKING);
            break;
        case AppState::SystemMode::SPEAKING:
            g_face->setState(FaceState::SPEAKING);
            break;
        case AppState::SystemMode::ERROR:
            g_face->setState(FaceState::ERROR);
            break;
    }
}

static void printHelp() {
    Serial.println(F("Serial commands:"));
    Serial.println(F("  IDLE BLINK WINK_LEFT WINK_RIGHT DIZZY"));
    Serial.println(F("  LOOK_LEFT LOOK_RIGHT LOOK_UP LOOK_DOWN"));
    Serial.println(F("  LISTENING THINKING SPEAKING ERROR"));
    Serial.println(F("  Bloub states: idle thinking wink wide alert notify exclaim"));
    Serial.println(F("    sleep egg hexagon play orbit burst comet swirl"));
    Serial.println(F("  Expressions: neutre attentif surpris excite heureux hilare"));
    Serial.println(F("    colere triste effraye mefiant confus curieux fier timide blase somnolent"));
    Serial.println(F("  English aliases: neutral attentive surprised excited happy hilarious"));
    Serial.println(F("    angry sad afraid suspicious confused curious proud shy bored sleepy"));
    Serial.println(F("  STATE <name> | EXPR <name> | CYCLE ON | CYCLE OFF"));
    Serial.println(F("  HELP | STATUS"));
}

static void printStatus() {
    if (!g_face) return;
    Serial.print(F("STATUS state="));
    Serial.print(g_face->currentStateName());
    Serial.print(F(" legacy="));
    Serial.print(g_face->usingLegacyState() ? F("yes") : F("no"));
    Serial.print(F(" blinkHeld="));
    Serial.print(g_face->blinkHeld() ? F("yes") : F("no"));
    Serial.print(F(" autoReturn="));
    Serial.print(g_face->autoReturnPending() ? F("yes") : F("no"));
    Serial.print(F(" look="));
    Serial.print(g_face->lookActive() ? F("yes") : F("no"));
    Serial.print(F(" cycle="));
    Serial.print(g_face->cycleEnabled() ? F("yes") : F("no"));
    Serial.println();
}

static void processSerialLine(const char* line) {
    if (!g_face) return;
    if (line[0] == 0) return;

    if (strcmp(line, "HELP") == 0 || strcmp(line, "?") == 0) {
        printHelp();
        return;
    }
    if (strcmp(line, "STATUS") == 0) {
        printStatus();
        return;
    }

    if (strcmp(line, "CYCLE ON") == 0 || strcmp(line, "CYCLE") == 0) {
        g_face->setCycleEnabled(true);
        Serial.print(F("OK: "));
        Serial.println(line);
        printStatus();
        return;
    }
    if (strcmp(line, "CYCLE OFF") == 0) {
        g_face->setCycleEnabled(false);
        Serial.print(F("OK: "));
        Serial.println(line);
        printStatus();
        return;
    }

    if (g_face->applyCommand(line)) {
        Serial.print(F("OK: "));
        Serial.println(line);
        printStatus();
    } else {
        Serial.print(F("ERR: unknown command: "));
        Serial.println(line);
    }
}

void setup() {
    Serial.begin(115200);
    // Note: do not block on while (!Serial) when using USB Serial/JTAG -
    // the device must boot and run even when no computer is attached.

    Serial.println(F("=== Pocket-Sized AI Companion Robot ==="));
    Serial.println(F("Board: Waveshare ESP32-S3-Touch-LCD-1.47"));
    Serial.println(F("Face: Bloub Circle (320x172 monochrome)"));

    // Initialize application state
    g_app_state = new AppState();

    // Initialize display manager
    g_display = new DisplayManager(DISPLAY_WIDTH, DISPLAY_HEIGHT,
                                   TFT_CS, TFT_DC, TFT_RST,
                                   TFT_MOSI, TFT_SCLK, TFT_BL);
    if (!g_display->begin()) {
        Serial.println(F("ERROR: Display initialization failed!"));
        while (1) {
            delay(1000);
        }
    }
    Serial.println(F("Display initialized."));

    // Initialize touch manager
    g_touch = new TouchManager(TOUCH_INT, TOUCH_RST);
    if (!g_touch->begin()) {
        Serial.println(F("WARNING: Touch controller initialization failed."));
    } else {
        Serial.println(F("Touch controller initialized."));
    }

    // Initialize face animation (replaces the splash/test screen).
    g_face = new FaceAnimation(g_display);
    if (!g_face->begin()) {
        Serial.println(F("ERROR: Face animation initialization failed!"));
        while (1) {
            delay(1000);
        }
    }
    Serial.println(F("Face animation initialized (idle + neutre)."));

    // Start in IDLE mode and render the first face frame immediately.
    g_app_state->setMode(AppState::SystemMode::IDLE);
    mapSystemModeToFace();

    g_lastFrameMs = millis();

    Serial.println(F("Ready. Type HELP for commands. Touch the screen to report coordinates."));
}

void loop() {
    // Update LVGL task handler
    lv_task_handler();

    // Handle touch input
    if (g_touch) {
        g_touch->update();
        if (g_touch->isTouched()) {
            Serial.print(F("Touch: x="));
            Serial.print(g_touch->getTouchX());
            Serial.print(F(", y="));
            Serial.println(g_touch->getTouchY());
        }
    }

    // Non-blocking serial line reader (commands end at newline).
    while (Serial.available()) {
        char c = static_cast<char>(Serial.read());
        if (c == '\r' || c == '\n') {
            if (g_serialLen > 0) {
                g_serialBuf[g_serialLen] = 0;
                processSerialLine(g_serialBuf);
                g_serialLen = 0;
            }
        } else if (g_serialLen < sizeof(g_serialBuf) - 1) {
            g_serialBuf[g_serialLen++] = c;
        }
    }

    // Non-blocking frame pacing with adaptive rate:
    // 60 FPS (16 ms) during morphs/blinks/orbit, 10 FPS (100 ms) for static states.
    uint32_t now = millis();
    uint32_t framePeriodMs = g_face ? g_face->frameRateHintMs(now) : kFramePeriodMs;
    if (now - g_lastFrameMs >= framePeriodMs) {
        g_lastFrameMs = now;
        if (g_face) {
            g_face->update();
            const uint32_t t0 = micros();
            g_display->flush();
            const uint32_t t1 = micros();
            Serial.print(F("FACE_TIMING flush="));
            Serial.print(t1 - t0);
            Serial.println(F("us"));
        }
    }
}
