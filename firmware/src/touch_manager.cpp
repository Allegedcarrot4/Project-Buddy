#include "touch_manager.h"
#include <Wire.h>

// I2C pins for AXS5106L touch controller (verified against Waveshare schematic)
static constexpr int8_t TOUCH_SDA = GPIO_NUM_42;  // TP_SDA
static constexpr int8_t TOUCH_SCL = GPIO_NUM_41;  // TP_SCL

TouchManager::TouchManager(int8_t int_pin, int8_t rst_pin)
    : m_int_pin(int_pin)
    , m_rst_pin(rst_pin)
    , m_touch(nullptr)
    , m_touched(false)
    , m_touch_x(0)
    , m_touch_y(0)
{
}

TouchManager::~TouchManager() {
    delete m_touch;
}

bool TouchManager::begin() {
    // Initialize I2C with verified touch controller pins
    Wire.begin(TOUCH_SDA, TOUCH_SCL);

    m_touch = new AXS5106L();

    if (!m_touch->begin()) {
        return false;
    }

    return true;
}

void TouchManager::update() {
    if (m_touch->touched()) {
        TS_Point p = m_touch->getPoint();
        m_touched = true;
        m_touch_x = p.x;
        m_touch_y = p.y;
    } else {
        m_touched = false;
    }
}

bool TouchManager::isTouched() const {
    return m_touched;
}

uint16_t TouchManager::getTouchX() const {
    return m_touch_x;
}

uint16_t TouchManager::getTouchY() const {
    return m_touch_y;
}
