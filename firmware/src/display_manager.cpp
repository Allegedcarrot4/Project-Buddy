#include "display_manager.h"

// ---------------------------------------------------------------------------
// Waveshare ESP32-S3-Touch-LCD-1.47 panel constants
//
// The panel is natively 172 (W) × 320 (H) portrait with a column offset of 34.
// Waveshare's example creates it as 172×320 with col_offset=34, then rotates
// to landscape 320×172. After rotation, that column offset becomes a row
// offset, so we configure the driver directly for landscape: 320×172 with
// row_offset=34.
// ---------------------------------------------------------------------------
static constexpr uint16_t PANEL_WIDTH  = 320;  // landscape width
static constexpr uint16_t PANEL_HEIGHT = 172;  // landscape height
static constexpr int8_t   COL_OFFSET   = 0;    // no column offset in landscape
static constexpr int8_t   ROW_OFFSET   = 34;   // former col_offset, now row offset
static constexpr uint8_t  ROTATION     = 1;    // landscape

// ---------------------------------------------------------------------------
// Helper: software drawing into the PSRAM frame buffer (16-bit RGB565)
// ---------------------------------------------------------------------------

static inline uint16_t colorToRgb565(uint32_t color) {
    // COLOR_BLACK = 0x000000, COLOR_WHITE = 0xFFFFFF
    bool white = (color == 0xFFFFFF);
    return white ? 0xFFFF : 0x0000;
}

void DisplayManager::swFillScreen(uint16_t color) {
    size_t px = static_cast<size_t>(m_fb_width) * m_fb_height;
    for (size_t i = 0; i < px; ++i) {
        m_framebuffer[i] = color;
    }
}

// Midpoint circle algorithm, fills a circle into the frame buffer.
void DisplayManager::swFillCircle(int16_t x0, int16_t y0, int16_t r, uint16_t color) {
    int16_t x = r;
    int16_t y = 0;
    int16_t err = 0;

    while (x >= y) {
        // Draw horizontal spans for each row of the octant
        for (int16_t dy = -y; dy <= y; ++dy) {
            int16_t yy = y0 + dy;
            if (yy < 0 || yy >= m_fb_height) continue;
            for (int16_t dx = -x; dx <= x; ++dx) {
                int16_t xx = x0 + dx;
                if (xx < 0 || xx >= m_fb_width) continue;
                m_framebuffer[(size_t)yy * m_fb_width + xx] = color;
            }
        }
        for (int16_t dy = -x; dy <= x; ++dy) {
            int16_t yy = y0 + dy;
            if (yy < 0 || yy >= m_fb_height) continue;
            for (int16_t dx = -y; dx <= y; ++dx) {
                int16_t xx = x0 + dx;
                if (xx < 0 || xx >= m_fb_width) continue;
                m_framebuffer[(size_t)yy * m_fb_width + xx] = color;
            }
        }

        if (err <= 0) {
            ++y;
            err += 2 * y + 1;
        }
        if (err > 0) {
            --x;
            err -= 2 * x + 1;
        }
    }
}

void DisplayManager::pushFramebuffer() {
    if (!m_gfx || !m_framebuffer) return;

    // Push the whole PSRAM buffer to the panel in one block transfer.
    // Arduino_GFX::draw16bitRGBBitmap accepts a buffer in RGB565 and writes
    // it directly to the display memory, so the finished frame appears all
    // at once instead of being drawn piecemeal (which caused flicker).
    m_gfx->draw16bitRGBBitmap(0, 0, m_framebuffer, m_fb_width, m_fb_height);
}

// ---------------------------------------------------------------------------
// Waveshare register initialization sequence
// ---------------------------------------------------------------------------

bool DisplayManager::lcdRegInit() {
    if (!m_gfx) return false;

    // Write a single 8-bit register value.
    auto wrReg8 = [this](uint8_t reg, uint8_t val) {
        m_gfx->writeCommand(reg);
        m_gfx->writeData(val);
    };

    // ---- Waveshare JD9853-compatible startup sequence ----
    // Sleep out
    wrReg8(0x11, 0x00);
    delay(120);

    // Color mode: 16-bit / pixel (RGB565)
    wrReg8(0x3A, 0x55);

    // Display on
    wrReg8(0x29, 0x00);
    delay(100);

    return true;
}

// ---------------------------------------------------------------------------
// DisplayManager
// ---------------------------------------------------------------------------

DisplayManager::DisplayManager(uint16_t width, uint16_t height,
                               int8_t cs, int8_t dc, int8_t rst,
                               int8_t mosi, int8_t sclk, int8_t bl)
    : m_width(width)
    , m_height(height)
    , m_bus(nullptr)
    , m_gfx(nullptr)
    , m_framebuffer(nullptr)
    , m_fb_width(width)
    , m_fb_height(height)
    , m_fb_psram(false)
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
    if (m_framebuffer) {
        if (m_fb_psram) {
            heap_caps_free(m_framebuffer);
        } else {
            free(m_framebuffer);
        }
        m_framebuffer = nullptr;
    }
    delete m_gfx;
    delete m_bus;
}

bool DisplayManager::begin() {
    // Create SPI bus with verified Waveshare pins
    // Per Waveshare docs: DC=GPIO45, CS=GPIO21, SCK=GPIO38, MOSI=GPIO39
    m_bus = new Arduino_ESP32SPI(m_dc, m_cs, m_sclk, m_mosi);

    // Create GFX driver for JD9853-compatible display.
    // Waveshare example: panel is 172×320 portrait with col_offset=34,
    // then rotated to landscape. We pass the native dimensions here and let
    // lcd_reg_init() set the rotation + address window, then setRotation(1)
    // for landscape.
    m_gfx = new Arduino_ST7789(m_bus, m_rst, 0 /* rotation */, true /* IPS */,
                               PANEL_WIDTH, PANEL_HEIGHT, COL_OFFSET, ROW_OFFSET);

    // Initialize the display controller
    if (!m_gfx->begin()) {
        return false;
    }

    // Run Waveshare's lcd_reg_init() startup sequence (sleep out, color mode,
    // address windows, display on). lcd_reg_init() already programs the memory
    // access control register (0x36) for landscape (MV=1), so we must NOT
    // call setRotation() here - it would overwrite that register value.
    if (!lcdRegInit()) {
        return false;
    }

    // Turn on backlight if pin is valid
    if (m_bl >= 0) {
        pinMode(m_bl, OUTPUT);
        digitalWrite(m_bl, HIGH);
    }

    // Allocate the PSRAM frame buffer for double buffering.
    // Size: width × height × 2 bytes (RGB565)
    size_t fb_size = static_cast<size_t>(m_width) * m_height * 2;
    m_framebuffer = (uint16_t*)heap_caps_malloc(fb_size, MALLOC_CAP_SPIRAM);
    m_fb_psram = (m_framebuffer != nullptr);
    if (!m_framebuffer) {
        // Fallback to regular RAM if PSRAM is unavailable
        m_framebuffer = (uint16_t*)malloc(fb_size);
    }
    if (!m_framebuffer) {
        return false;
    }

    // Clear the frame buffer and push it to the panel
    swFillScreen(colorToRgb565(COLOR_BLACK));
    pushFramebuffer();

    return true;
}

void DisplayManager::clearScreen(uint32_t color) {
    swFillScreen(colorToRgb565(color));
}

void DisplayManager::flush() {
    // Push the finished frame from the PSRAM buffer to the panel in one
    // block transfer, eliminating per-frame flicker.
    pushFramebuffer();
}

void DisplayManager::drawPixel(int16_t x, int16_t y, uint32_t color) {
    if (x < 0 || x >= m_fb_width || y < 0 || y >= m_fb_height) return;
    if (!m_framebuffer) return;
    m_framebuffer[(size_t)y * m_fb_width + x] = colorToRgb565(color);
}

void DisplayManager::drawRect(int16_t x, int16_t y, int16_t w, int16_t h, uint32_t color) {
    if (!m_framebuffer) return;
    uint16_t c = colorToRgb565(color);
    // Top and bottom edges
    for (int16_t i = 0; i < w; ++i) {
        int16_t xx = x + i;
        if (xx < 0 || xx >= m_fb_width) continue;
        if (y >= 0 && y < m_fb_height) m_framebuffer[(size_t)y * m_fb_width + xx] = c;
        if (y + h - 1 >= 0 && y + h - 1 < m_fb_height)
            m_framebuffer[(size_t)(y + h - 1) * m_fb_width + xx] = c;
    }
    // Left and right edges
    for (int16_t i = 0; i < h; ++i) {
        int16_t yy = y + i;
        if (yy < 0 || yy >= m_fb_height) continue;
        if (x >= 0 && x < m_fb_width) m_framebuffer[(size_t)yy * m_fb_width + x] = c;
        if (x + w - 1 >= 0 && x + w - 1 < m_fb_width)
            m_framebuffer[(size_t)yy * m_fb_width + (x + w - 1)] = c;
    }
}

void DisplayManager::fillRect(int16_t x, int16_t y, int16_t w, int16_t h, uint32_t color) {
    if (!m_framebuffer) return;
    uint16_t c = colorToRgb565(color);
    int16_t x0 = x < 0 ? 0 : x;
    int16_t y0 = y < 0 ? 0 : y;
    int16_t x1 = x + w - 1;
    int16_t y1 = y + h - 1;
    if (x1 >= m_fb_width) x1 = m_fb_width - 1;
    if (y1 >= m_fb_height) y1 = m_fb_height - 1;
    for (int16_t yy = y0; yy <= y1; ++yy) {
        for (int16_t xx = x0; xx <= x1; ++xx) {
            m_framebuffer[(size_t)yy * m_fb_width + xx] = c;
        }
    }
}

void DisplayManager::drawLine(int16_t x0, int16_t y0, int16_t x1, int16_t y1, uint32_t color) {
    if (!m_framebuffer) return;
    uint16_t c = colorToRgb565(color);
    int16_t dx = abs(x1 - x0);
    int16_t dy = abs(y1 - y0);
    int16_t sx = (x0 < x1) ? 1 : -1;
    int16_t sy = (y0 < y1) ? 1 : -1;
    int16_t err = dx - dy;

    while (true) {
        if (x0 >= 0 && x0 < m_fb_width && y0 >= 0 && y0 < m_fb_height) {
            m_framebuffer[(size_t)y0 * m_fb_width + x0] = c;
        }
        if (x0 == x1 && y0 == y1) break;
        int16_t e2 = 2 * err;
        if (e2 > -dy) { err -= dy; x0 += sx; }
        if (e2 < dx) { err += dx; y0 += sy; }
    }
}

void DisplayManager::drawCircle(int16_t x0, int16_t y0, int16_t r, uint32_t color) {
    // Midpoint algorithm to draw only the perimeter pixels.
    if (!m_framebuffer) return;
    uint16_t c = colorToRgb565(color);
    int16_t x = r;
    int16_t y = 0;
    int16_t err = 0;

    auto set = [&](int16_t cx, int16_t cy) {
        if (cx >= 0 && cx < m_fb_width && cy >= 0 && cy < m_fb_height) {
            m_framebuffer[(size_t)cy * m_fb_width + cx] = c;
        }
    };

    while (x >= y) {
        set(x0 + x, y0 + y);
        set(x0 + y, y0 + x);
        set(x0 - y, y0 + x);
        set(x0 - x, y0 + y);
        set(x0 - x, y0 - y);
        set(x0 - y, y0 - x);
        set(x0 + y, y0 - x);
        set(x0 + x, y0 - y);

        if (err <= 0) {
            ++y;
            err += 2 * y + 1;
        }
        if (err > 0) {
            --x;
            err -= 2 * x + 1;
        }
    }
}

void DisplayManager::fillCircle(int16_t x0, int16_t y0, int16_t r, uint32_t color) {
    swFillCircle(x0, y0, r, colorToRgb565(color));
}

void DisplayManager::fillRoundRect(int16_t x, int16_t y, int16_t w, int16_t h, int16_t r, uint32_t color) {
    if (!m_framebuffer) return;
    uint16_t c = colorToRgb565(color);
    // Fill the interior rectangle
    fillRect(x + r, y, w - 2 * r, h, color);
    fillRect(x, y + r, w, h - 2 * r, color);
    // Fill the four corner quarters
    auto fillQuarter = [&](int16_t cx, int16_t cy, int16_t dxsgn, int16_t dysgn) {
        int16_t xx = r;
        int16_t yy = 0;
        int16_t err = 0;
        while (xx >= yy) {
            for (int16_t i = -yy; i <= yy; ++i) {
                int16_t px = cx + dxsgn * xx;
                int16_t py = cy + dysgn * i;
                if (px >= x && px < x + w && py >= y && py < y + h) {
                    m_framebuffer[(size_t)py * m_fb_width + px] = c;
                }
            }
            for (int16_t i = -xx; i <= xx; ++i) {
                int16_t px = cx + dxsgn * yy;
                int16_t py = cy + dysgn * i;
                if (px >= x && px < x + w && py >= y && py < y + h) {
                    m_framebuffer[(size_t)py * m_fb_width + px] = c;
                }
            }
            if (err <= 0) { ++yy; err += 2 * yy + 1; }
            if (err > 0) { --xx; err -= 2 * xx + 1; }
        }
    };
    fillQuarter(x + r, y + r, 1, 1);
    fillQuarter(x + w - 1 - r, y + r, -1, 1);
    fillQuarter(x + r, y + h - 1 - r, 1, -1);
    fillQuarter(x + w - 1 - r, y + h - 1 - r, -1, -1);
}

void DisplayManager::drawTextCentered(const char* text, int16_t y, uint32_t color, uint8_t text_size) {
    // Text rendering bypasses the frame buffer and draws directly into the
    // panel via Arduino_GFX. Text is only used in the setup/test screen, not
    // in the per-frame animation loop, so it does not contribute to flicker.
    m_gfx->setTextSize(text_size);
    int16_t x1, y1;
    uint16_t w, h;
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
