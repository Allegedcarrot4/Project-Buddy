#ifndef DISPLAY_MANAGER_H
#define DISPLAY_MANAGER_H

#include <Arduino.h>
#include <esp_heap_caps.h>
#include <lvgl.h>
#include <Adafruit_GFX.h>
#include <Arduino_GFX.h>

/**
 * DisplayManager - Handles display initialization and low-level drawing
 * Strictly monochrome: only black (#000000) and white (#FFFFFF)
 * Uses Arduino_GFX (GFX_Library_for_Arduino) with JD9853-compatible ST7789 driver
 * as recommended by Waveshare official documentation.
 *
 * The Waveshare panel is natively 172×320 portrait with a column offset of 34.
 * It is rotated to landscape (320×172) at init time.
 *
 * Drawing is double-buffered: all draw calls write to a PSRAM frame buffer,
 * and flush() pushes the completed frame to the display in one block transfer,
 * eliminating per-frame flicker.
 */
class DisplayManager {
public:
    DisplayManager(uint16_t width, uint16_t height,
                   int8_t cs, int8_t dc, int8_t rst,
                   int8_t mosi, int8_t sclk, int8_t bl);

    ~DisplayManager();

    bool begin();

    void clearScreen(uint32_t color);
    void flush();

    void drawPixel(int16_t x, int16_t y, uint32_t color);
    void drawRect(int16_t x, int16_t y, int16_t w, int16_t h, uint32_t color);
    void fillRect(int16_t x, int16_t y, int16_t w, int16_t h, uint32_t color);
    void drawLine(int16_t x0, int16_t y0, int16_t x1, int16_t y1, uint32_t color);
    void drawCircle(int16_t x0, int16_t y0, int16_t r, uint32_t color);
    void fillCircle(int16_t x0, int16_t y0, int16_t r, uint32_t color);
    void fillRoundRect(int16_t x, int16_t y, int16_t w, int16_t h, int16_t r, uint32_t color);

    /**
     * Draw text centered horizontally at the given Y position.
     * Monochrome: color must be COLOR_BLACK or COLOR_WHITE.
     */
    void drawTextCentered(const char* text, int16_t y, uint32_t color, uint8_t text_size = 1);

    uint16_t width() const;
    uint16_t height() const;

    Arduino_GFX* getGfx() { return m_gfx; }

    // Direct RGB565 PSRAM frame buffer access for full-frame renderers such as
    // FaceAnimation. Call flush() after writing a frame to present it.
    uint16_t* getFramebuffer() { return m_framebuffer; }
    size_t framebufferPixels() const { return static_cast<size_t>(m_fb_width) * m_fb_height; }

private:
    uint16_t m_width;
    uint16_t m_height;
    int8_t m_cs;
    int8_t m_dc;
    int8_t m_rst;
    int8_t m_mosi;
    int8_t m_sclk;
    int8_t m_bl;
    Arduino_ESP32SPI* m_bus;
    Arduino_GFX* m_gfx;

    // PSRAM frame buffer for double buffering
    uint16_t* m_framebuffer;
    uint16_t m_fb_width;
    uint16_t m_fb_height;
    bool m_fb_psram;  // true if allocated from PSRAM, false if from regular RAM

    // Waveshare panel register initialization sequence
    bool lcdRegInit();

    // Software drawing into the PSRAM frame buffer
    void swFillScreen(uint16_t color);
    void swFillCircle(int16_t x0, int16_t y0, int16_t r, uint16_t color);
    void pushFramebuffer();
};

#endif // DISPLAY_MANAGER_H
