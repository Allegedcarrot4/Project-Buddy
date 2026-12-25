#ifndef TOUCH_MANAGER_H
#define TOUCH_MANAGER_H

#include <Arduino.h>
#include <AXS5106L.h>

/**
 * TouchManager - Handles capacitive touch input
 * Uses AXS5106L driver from Waveshare official demo package (offline install).
 */
class TouchManager {
public:
    TouchManager(int8_t int_pin, int8_t rst_pin);

    ~TouchManager();

    bool begin();

    void update();

    bool isTouched() const;

    uint16_t getTouchX() const;
    uint16_t getTouchY() const;

private:
    int8_t m_int_pin;
    int8_t m_rst_pin;
    AXS5106L* m_touch;
    bool m_touched;
    uint16_t m_touch_x;
    uint16_t m_touch_y;
};

#endif // TOUCH_MANAGER_H
