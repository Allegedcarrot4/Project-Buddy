#include "simple_face.h"

#include <esp_heap_caps.h>
#include <math.h>
#include <new>

SimpleFace::SimpleFace(DisplayManager* display)
    : m_display(display)
{
}

SimpleFace::~SimpleFace()
{
}

bool SimpleFace::begin()
{
    // Nothing to allocate on heap; we write directly into the display's
    // PSRAM framebuffer.
    return m_display != nullptr && m_display->getFramebuffer() != nullptr;
}

void SimpleFace::update(double now)
{
    updateBlink(now);
    updateGaze(now);
    updateExpressionGeometry();
}

void SimpleFace::render()
{
    renderFace(clockSeconds());
}

void SimpleFace::renderFace(double now)
{
    if (!m_display || !m_display->getFramebuffer()) return;

    uint16_t* fb = m_display->getFramebuffer();
    const int width = m_display->width();
    const int height = m_display->height();

    // Clear framebuffer to black
    const size_t px = static_cast<size_t>(width) * static_cast<size_t>(height);
    for (size_t i = 0; i < px; ++i) {
        fb[i] = kRgb565Black;
    }

    drawBody();

    // Update blink/gaze/expression each frame
    updateBlink(now);
    updateGaze(now);
    updateExpressionGeometry();

    // Draw left eye
    const double eyeSepPx = kEyeSep * kFaceRadiusPx;
    const double eyeCX = kFaceCenterX - kFaceRadiusPx * kEyeSep / 2.0;
    const double eyeCY = kFaceCenterY;
    const double eyeW = kEyeW * kFaceRadiusPx;
    const double eyeH = kEyeH * kFaceRadiusPx * m_blinkLid;
    drawEye(eyeCX, eyeCY, eyeW, eyeH, m_blinkLid, m_eyeTiltL);

    // Draw right eye
    const double eyeCX2 = kFaceCenterX + kFaceRadiusPx * kEyeSep / 2.0;
    drawEye(eyeCX2, eyeCY, eyeW, eyeH, m_blinkLid, m_eyeTiltR);
}

void SimpleFace::drawBody()
{
    if (!m_display || !m_display->getFramebuffer()) return;
    uint16_t* fb = m_display->getFramebuffer();
    const int width = m_display->width();
    const int height = m_display->height();

    const uint16_t cx = static_cast<uint16_t>(kFaceCenterX);
    const uint16_t cy = static_cast<uint16_t>(kFaceCenterY);
    const uint16_t r = static_cast<uint16_t>(kFaceRadiusPx);

    fillCircle(cx, cy, r, kRgb565White);
}

void SimpleFace::drawEye(double cx, double cy, double w, double h, double lid, double tilt)
{
    if (!m_display || !m_display->getFramebuffer()) return;
    uint16_t* fb = m_display->getFramebuffer();
    const int width = m_display->width();
    const int height = m_display->height();

    // Apply lid: height shrinks toward closed height
    const double closedH = kEyeClosedHeight * kFaceRadiusPx;
    const double fullH = kEyeH * kFaceRadiusPx;
    const double curH = fullH * (1.0 - lid) + closedH * lid;

    if (curH <= 0.0) return;

    // Convert to pixel coordinates
    const int16_t cxI = static_cast<int16_t>(cx);
    const int16_t cyI = static_cast<int16_t>(cy);
    const uint16_t wI = static_cast<uint16_t>(w);
    const uint16_t hI = static_cast<uint16_t>(curH);

    if (wI <= 0 || hI <= 0) return;

    // Apply tilt by shearing: draw pill then rotate conceptually.
    // For simplicity on ESP32, draw an axis-aligned pill; tilt is approximated
    // by slightly offsetting the center to give a slight lean.
    const int16_t offsetX = static_cast<int16_t>(tilt * 2.0); // small lean
    const int16_t cxShifted = cxI + offsetX;

    fillPill(cxShifted, cyI, wI, hI, kRgb565Black);
}

void SimpleFace::fillPill(double cx, double cy, double w, double h, uint16_t color)
{
    if (!m_display || !m_display->getFramebuffer()) return;
    uint16_t* fb = m_display->getFramebuffer();
    const int width = m_display->width();
    const int height = m_display->height();

    const int16_t cxI = static_cast<int16_t>(cx);
    const int16_t cyI = static_cast<int16_t>(cy);
    const int16_t wI = static_cast<int16_t>(w);
    const int16_t hI = static_cast<int16_t>(h);

    if (wI <= 0 || hI <= 0) return;

    const int16_t hw = wI / 2;
    const int16_t hh = hI / 2;

    // Clamp to screen bounds
    const int16_t x0 = cxI - hw;
    const int16_t x1 = cxI + hw;
    const int16_t y0 = cyI - hh;
    const int16_t y1 = cyI + hh;

    if (x1 < 0 || y1 < 0 || x0 >= width || y0 >= height) return;

    // Clamp to screen
    const int16_t sx0 = x0 < 0 ? 0 : x0;
    const int16_t sy0 = y0 < 0 ? 0 : y0;
    const int16_t sx1 = x1 >= width ? width - 1 : x1;
    const int16_t sy1 = y1 >= height ? height - 1 : y1;

    // Fill rectangle
    for (int16_t y = sy0; y <= sy1; ++y) {
        uint16_t* row = fb + static_cast<size_t>(y) * width;
        for (int16_t x = sx0; x <= sx1; ++x) {
            row[x] = color;
        }
    }

    // Round the corners: draw semicircle caps at left and right
    // Left cap
    const int16_t capX = cxI - hw;
    const int16_t capY = cyI;
    const int16_t capR = hh;

    for (int16_t dy = -hh; y0 <= sy1 && dy <= hh; ++dy) {
        const int16_t yy = cyI + dy;
        if (yy < 0 || yy >= height) continue;
        const int16_t dx = static_cast<int16_t>(sqrtf(static_cast<float>(hh * hh - dy * dy)));
        const int16_t px0 = capX - dx;
        const int16_t px1 = capX + dx;
        uint16_t* row = fb + static_cast<size_t>(yy) * width;
        for (int16_t x = px0; x <= px1; ++x) {
            if (x >= 0 && x < width) {
                row[x] = color;
            }
        }
    }

    // Right cap
    const int16_t capX2 = cxI + hw;
    for (int16_t dy = -hh; dy <= hh; ++dy) {
        const int16_t yy = cyI + dy;
        if (yy < 0 || yy >= height) continue;
        const int16_t dx = static_cast<int16_t>(sqrtf(static_cast<float>(hh * hh - dy * dy)));
        const int16_t px0 = capX2 - dx;
        const int16_t px1 = capX2 + dx;
        uint16_t* row = fb + static_cast<size_t>(yy) * width;
        for (int16_t x = px0; x <= px1; ++x) {
            if (x >= 0 && x < width) {
                row[x] = color;
            }
        }
    }
}

void SimpleFace::fillCircle(uint16_t cx, uint16_t cy, uint16_t r, uint16_t color)
{
    if (!m_display || !m_display->getFramebuffer()) return;
    uint16_t* fb = m_display->getFramebuffer();
    const int width = m_display->width();
    const int height = m_display->height();

    int16_t x = r;
    int16_t y = 0;
    int16_t err = 0;

    while (x >= y) {
        // Draw horizontal spans for each row of the octant
        for (int16_t dy = -y; dy <= y; ++dy) {
            int16_t yy = cy + dy;
            if (yy < 0 || yy >= height) continue;
            for (int16_t dx = -x; dx <= x; ++dx) {
                int16_t xx = cx + dx;
                if (xx < 0 || xx >= width) continue;
                fb[static_cast<size_t>(yy) * width + xx] = color;
            }
        }
        for (int16_t dy = -x; dy <= x; ++dy) {
            int16_t yy = cy + dy;
            if (yy < 0 || yy >= height) continue;
            for (int16_t dx = -y; dx <= y; ++dx) {
                int16_t xx = cx + dx;
                if (xx < 0 || xx >= width) continue;
                fb[static_cast<size_t>(yy) * width + xx] = color;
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

void SimpleFace::updateBlink(double now)
{
    // Held blink takes priority
    if (m_blinkHeld) {
        // Close over 0.081 s, open over 0.099 s
        const double target = 0.0;
        if (m_blinkHoldLid != target) {
            const double duration = 0.081 * fabs(target - m_blinkHoldLid);
            if (duration > 0.0) {
                const double k = clamp((now - m_blinkHoldAt) / duration, 0.0, 1.0);
                m_blinkLid = m_blinkHoldLid + (target - m_blinkHoldLid) * k;
            }
        }
        return;
    }

    // Natural blink schedule: deterministic, starts at 1.4 s
    static const double blinkSchedule[] = {
        1.4, 3.3, 6.0, 7.7, 10.4, 13.1, 15.8, 18.5, 21.2, 23.9,
        26.6, 29.3, 32.0, 34.7, 37.4, 40.1, 42.8, 45.5, 48.2, 50.9,
        53.6, 56.3, 59.0, 61.7, 64.4, 67.1, 69.8, 72.5, 75.2, 77.9,
        80.6, 83.3, 86.0, 88.7, 91.4, 94.1, 96.8, 99.5
    };
    constexpr int blinkCount = 36;

    // Find current blink
    for (int i = 0; i < blinkCount; ++i) {
        const double start = blinkSchedule[i];
        if (now < start) break;

        const double k = (now - start) / 0.18;
        if (k >= 0.0 && k <= 1.0) {
            // Blink curve: close fast (40%), open slower (60%)
            if (k < 0.45) {
                m_blinkLid = 1.0 - k / 0.45;
            } else {
                m_blinkLid = (k - 0.45) / 0.55;
            }
            return;
        }
    }
    m_blinkLid = 1.0;
}

void SimpleFace::updateGaze(double now)
{
    // Blend look target with gaze drift
    double targetYaw = m_lookYaw;
    double targetPitch = m_lookPitch;

    // If no active look, drift randomly
    if (!m_lookActive) {
        const double elapsed = now - m_gazeStart;
        if (elapsed >= m_gazeInterval) {
            m_gazeStart = now;
            m_gazeFromYaw = m_gazeToYaw;
            m_gazeFromPitch = m_gazeToPitch;
            m_gazeToYaw = (random(0, 200) - 100) * 0.1; // -10 to +10 degrees
            m_gazeToPitch = (random(0, 100) - 50) * 0.1;  // -5 to +5 degrees
            m_gazeInterval = 3.0 + random(0, 200) * 0.01; // 3-5 s
        }

        const double elapsedRatio = (now - m_gazeStart) / m_gazeInterval;
        const double eased = easeOutQuint(clamp(elapsedRatio, 0.0, 1.0));
        targetYaw = m_gazeFromYaw + (m_gazeToYaw - m_gazeFromYaw) * eased;
        targetPitch = m_gazeFromPitch + (m_gazeToPitch - m_gazeFromPitch) * eased;
    } else {
        // Blend toward look target
        const double elapsed = now - m_lookAt;
        const double k = clamp(elapsed / m_lookMorph, 0.0, 1.0);
        const double eased = easeOutQuint(k);
        targetYaw = m_lookFromYaw + (m_lookYaw - m_lookFromYaw) * eased;
        targetPitch = m_lookFromPitch + (m_lookPitch - m_lookFromPitch) * eased;
    }

    m_eyeTiltL = targetYaw * 0.5;   // tilt follows gaze
    m_eyeTiltR = -targetYaw * 0.5;  // opposite tilt
}

void SimpleFace::updateExpressionGeometry()
{
    switch (m_expr) {
        case bloub::ExpressionId::Neutre:
            m_eyeW = 0.186;
            m_eyeH = 0.412;
            break;
        case bloub::ExpressionId::Attentif:
            m_eyeW = 0.210;
            m_eyeH = 0.440;
            break;
        case bloub::ExpressionId::Surpris:
            m_eyeW = 0.450;
            m_eyeH = 0.470;
            break;
        case bloub::ExpressionId::Excite:
            m_eyeW = 0.400;
            m_eyeH = 0.560;
            break;
        case bloub::ExpressionId::Heureux:
            m_eyeW = 0.270;
            m_eyeH = 0.170;
            break;
        case bloub::ExpressionId::Hilare:
            m_eyeW = 0.340;
            m_eyeH = 0.130;
            break;
        case bloub::ExpressionId::Colere:
            m_eyeW = 0.340;
            m_eyeH = 0.150;
            break;
        case bloub::ExpressionId::Triste:
            m_eyeW = 0.220;
            m_eyeH = 0.400;
            break;
        case bloub::ExpressionId::Effraye:
            m_eyeW = 0.400;
            m_eyeH = 0.600;
            break;
        case bloub::ExpressionId::Mefiant:
            m_eyeW = 0.210;
            m_eyeH = 0.400;
            break;
        case bloub::ExpressionId::Confus:
            m_eyeW = 0.200;
            m_eyeH = 0.440;
            break;
        case bloub::ExpressionId::Curieux:
            m_eyeW = 0.240;
            m_eyeH = 0.460;
            break;
        case bloub::ExpressionId::Fier:
            m_eyeW = 0.300;
            m_eyeH = 0.150;
            break;
        case bloub::ExpressionId::Timide:
            m_eyeW = 0.170;
            m_eyeH = 0.300;
            break;
        case bloub::ExpressionId::Blase:
            m_eyeW = 0.300;
            m_eyeH = 0.120;
            break;
        case bloub::ExpressionId::Somnolent:
            m_eyeW = 0.200;
            m_eyeH = 0.420;
            break;
        default:
            m_eyeW = 0.186;
            m_eyeH = 0.412;
            break;
    }
}

void SimpleFace::setState(FaceState state)
{
    m_legacyState = state;
    m_lookActive = false;

    switch (state) {
        case FaceState::IDLE:
            m_expr = bloub::ExpressionId::Neutre;
            m_blinkHeld = false;
            break;
        case FaceState::BLINK:
            m_expr = bloub::ExpressionId::Neutre;
            m_blinkHeld = true;
            m_blinkHoldLid = m_blinkLid;
            m_blinkHoldAt = millis() / 1000.0;
            break;
        case FaceState::WINK_LEFT:
            m_expr = bloub::ExpressionId::Neutre;
            m_blinkHeld = false;
            break;
        case FaceState::WINK_RIGHT:
            m_expr = bloub::ExpressionId::Neutre;
            m_blinkHeld = false;
            break;
        case FaceState::DIZZY:
            m_expr = bloub::ExpressionId::Neutre;
            m_blinkHeld = false;
            break;
        case FaceState::LOOK_LEFT:
            m_expr = bloub::ExpressionId::Neutre;
            m_lookActive = true;
            m_lookFromYaw = m_lookYaw;
            m_lookFromPitch = m_lookPitch;
            m_lookYaw = -32.0;
            m_lookPitch = 28.62;
            m_lookMix = 1.0;
            m_lookAt = millis() / 1000.0;
            break;
        case FaceState::LOOK_RIGHT:
            m_expr = bloub::ExpressionId::Neutre;
            m_lookActive = true;
            m_lookFromYaw = m_lookYaw;
            m_lookFromPitch = m_lookPitch;
            m_lookYaw = 56.0;
            m_lookPitch = 28.62;
            m_lookMix = 1.0;
            m_lookAt = millis() / 1000.0;
            break;
        case FaceState::LOOK_UP:
            m_expr = bloub::ExpressionId::Neutre;
            m_lookActive = true;
            m_lookFromYaw = m_lookYaw;
            m_lookFromPitch = m_lookPitch;
            m_lookYaw = 28.49;
            m_lookPitch = 44.0;
            m_lookMix = 1.0;
            m_lookAt = millis() / 1000.0;
            break;
        case FaceState::LOOK_DOWN:
            m_expr = bloub::ExpressionId::Neutre;
            m_lookActive = true;
            m_lookFromYaw = m_lookYaw;
            m_lookFromPitch = m_lookPitch;
            m_lookYaw = 28.49;
            m_lookPitch = 4.0;
            m_lookMix = 1.0;
            m_lookAt = millis() / 1000.0;
            break;
        case FaceState::LISTENING:
            m_expr = bloub::ExpressionId::Attentif;
            m_blinkHeld = false;
            break;
        case FaceState::THINKING:
            m_expr = bloub::ExpressionId::Thinking;
            m_blinkHeld = false;
            break;
        case FaceState::SPEAKING:
            m_expr = bloub::ExpressionId::Heureux;
            m_blinkHeld = false;
            break;
        case FaceState::ERROR:
            m_expr = bloub::ExpressionId::Alert;
            m_blinkHeld = false;
            break;
    }

    // Auto-return timers
    m_autoReturnPending = false;
    m_autoReturnStartSec = 0.0;
    m_autoReturnDurationSec = 0.0;
    if (state == FaceState::WINK_LEFT || state == FaceState::WINK_RIGHT) {
        m_autoReturnPending = true;
        m_autoReturnStartSec = millis() / 1000.0;
        m_autoReturnDurationSec = 1.6;
    } else if (state == FaceState::DIZZY) {
        m_autoReturnPending = true;
        m_autoReturnStartSec = millis() / 1000.0;
        m_autoReturnDurationSec = 3.4;
    }
}

void SimpleFace::setExpression(bloub::ExpressionId expr)
{
    m_expr = expr;
}

void SimpleFace::setBlinkHold(bool hold, double now)
{
    if (hold == m_blinkHeld) return;
    m_blinkHeld = hold;
    m_blinkHoldLid = m_blinkLid;
    m_blinkHoldAt = now;
}

void SimpleFace::setLook(double yaw, double pitch, double mix, double now)
{
    m_lookYaw = yaw;
    m_lookPitch = pitch;
    m_lookMix = mix;
    m_lookActive = true;
    m_lookFromYaw = m_lookYaw;
    m_lookFromPitch = m_lookPitch;
    m_lookAt = now;
}

void SimpleFace::clearLook(double now)
{
    m_lookActive = false;
    m_lookMix = 0.0;
}

// ------------------------------------------------------------------
// Math helpers
// ------------------------------------------------------------------

inline double clamp(double v, double lo, double hi)
{
    return v < lo ? lo : (v > hi ? hi : v);
}

inline double lerp(double a, double b, double t)
{
    return a + (b - a) * t;
}

inline double easeOutQuint(double t)
{
    return 1.0 - (1.0 - t) * (1.0 - t) * (1.0 - t) * (1.0 - t) * (1.0 - t);
}

double SimpleFace::clockSeconds()
{
    const uint32_t ms = millis();
    return static_cast<double>(ms) / 1000.0;
}
