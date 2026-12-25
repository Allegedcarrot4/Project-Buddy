#include "display_manager.h"

DisplayManager::DisplayManager(uint16_t width, uint16_t height,
                               int8_t cs, int8_t dc, int8_t rst,
                               int8_t mosi, int8_t sclk, int8_t bl)
    : m_width(width)
    , m_height(height)
    , m_bus(nullptr)
    , m_gfx(nullptr)
{
    // Store pin configuration for initialization in begin()
    m_cs = cs;
    m_dc = dc;
    m_rst = rst;
    m_mosi = mosi;
    m_sclk = sclk;
    m_bl = bl;
}

DisplayManager::~DisplayManager() {
    delete m_gfx;
    delete m_bus;
}

bool DisplayManager::begin() {
    // Create SPI bus with verified Waveshare pins
    // Per Waveshare docs: DC=GPIO45, CS=GPIO21, SCK=GPIO38, MOSI=GPIO39
    m_bus = new Arduino_ESP32SPI(m_dc, m_cs, m_sclk, m_mosi);

    // Create GFX driver for JD9853-compatible display
    // Per Waveshare example: RST=GPIO40, rotation=0, IPS=true,
    // width=320, height=172, col_offset=0, row_offset=34
    m_gfx = new Arduino_ST7789(m_bus, m_rst, 0 /* rotation */, true /* IPS */,
                               m_width, m_height, 0 /* col_offset */, 34 /* row_offset */);

    // Initialize the display
    if (!m_gfx->begin()) {
        return false;
    }

    // Set rotation for landscape orientation
    m_gfx->setRotation(0);

    // Turn on backlight if pin is valid
    if (m_bl >= 0) {
        pinMode(m_bl, OUTPUT);
        digitalWrite(m_bl, HIGH);
    }

    // Fill screen with black (monochrome)
    m_gfx->fillScreen(BLACK);

    return true;
}

void DisplayManager::clearScreen(uint32_t color) {
    m_gfx->fillScreen(color);
}

void DisplayManager::flush() {
    // Arduino_GFX draws immediately; no explicit flush needed
}

void DisplayManager::drawPixel(int16_t x, int16_t y, uint32_t color) {
    m_gfx->drawPixel(x, y, color);
}

void DisplayManager::drawRect(int16_t x, int16_t y, int16_t w, int16_t h, uint32_t color) {
    m_gfx->drawRect(x, y, w, h, color);
}

void DisplayManager::fillRect(int16_t x, int16_t y, int16_t w, int16_t h, uint32_t color) {
    m_gfx->fillRect(x, y, w, h, color);
}

void DisplayManager::drawLine(int16_t x0, int16_t y0, int16_t x1, int16_t y1, uint32_t color) {
    m_gfx->drawLine(x0, y0, x1, y1, color);
}

void DisplayManager::drawCircle(int16_t x0, int16_t y0, int16_t r, uint32_t color) {
    m_gfx->drawCircle(x0, y0, r, color);
}

void DisplayManager::fillCircle(int16_t x0, int16_t y0, int16_t r, uint32_t color) {
    m_gfx->fillCircle(x0, y0, r, color);
}

void DisplayManager::fillRoundRect(int16_t x, int16_t y, int16_t w, int16_t h, int16_t r, uint32_t color) {
    m_gfx->fillRoundRect(x, y, w, h, r, color);
}

void DisplayManager::drawTextCentered(const char* text, int16_t y, uint32_t color, uint8_t text_size) {
    int16_t x1, y1;
    uint16_t w, h;
    m_gfx->setTextSize(text_size);
    m_gfx->getTextBounds(text, 0, y, &x1, &y1, &w, &h);
    int16_t x = (m_width - w) / 2;
    m_gfx->setCursor(x, y);
    m_gfx->setTextColor(color);
    m_gfx->print(text);
}

uint16_t DisplayManager::width() const {
    return m_width;
}

uint16_t DisplayManager::height() const {
    return m_height;
}
