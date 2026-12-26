/**
 * Pocket-Sized AI Companion Robot - Main Firmware
 * Board: Waveshare ESP32-S3-Touch-LCD-1.47
 * Display: 320 x 172 touchscreen (landscape; panel is 172x320 portrait
 *          natively with col_offset=34, rotated at init time)
 * 
 * Stage 1: Screen initialization - black and white interface
 */

#include <Arduino.h>
#include <lvgl.h>
#include <Adafruit_GFX.h>
#include <Arduino_GFX.h>
#include <AXS5106L.h>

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

// Global managers
DisplayManager* g_display = nullptr;
TouchManager* g_touch = nullptr;
FaceAnimation* g_face = nullptr;
AppState* g_app_state = nullptr;

void setup() {
    Serial.begin(115200);
    // Note: do not block on while (!Serial) when using USB Serial/JTAG -
    // the device must boot and run even when no computer is attached.

    Serial.println(F("=== Pocket-Sized AI Companion Robot ==="));
    Serial.println(F("Stage 1: Screen Initialization"));
    Serial.println(F("Board: Waveshare ESP32-S3-Touch-LCD-1.47"));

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
    Serial.println(F("Display initialized successfully."));

    // Initialize touch manager
    g_touch = new TouchManager(TOUCH_INT, TOUCH_RST);
    if (!g_touch->begin()) {
        Serial.println(F("WARNING: Touch controller initialization failed."));
    } else {
        Serial.println(F("Touch controller initialized successfully."));
    }

    // Initialize face animation
    g_face = new FaceAnimation(g_display);
    g_face->setState(FaceState::IDLE);
    Serial.println(F("Face animation initialized."));

    // Clear screen to black (monochrome)
    g_display->clearScreen(COLOR_BLACK);
    g_display->flush();

    // === Minimal Screen-and-Touch Test ===
    // Displays pure black background with pure white text
    // Touch the screen to see touch coordinates reported via Serial
    g_display->fillRect(0, 0, g_display->width(), g_display->height(), COLOR_BLACK);
    g_display->drawTextCentered("Pocket AI", g_display->height() / 2 - 20, COLOR_WHITE, 2);
    g_display->drawTextCentered("Companion", g_display->height() / 2 + 10, COLOR_WHITE, 2);
    g_display->flush();

    Serial.println(F("Stage 1 complete. Screen ready."));
    Serial.println(F("Touch the screen to test touch input."));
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

    // Update face animation
    if (g_face) {
        g_face->update();
    }

    // Small delay to prevent watchdog trigger and allow other tasks
    delay(5);
}
