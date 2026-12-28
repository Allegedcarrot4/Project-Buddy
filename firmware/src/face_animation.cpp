#include "face_animation.h"

#include <esp_heap_caps.h>
#include <new>

#include "bloub_data.h"
#include "bloub_engine.h"
#include "bloub_raster.h"
#include "simple_face.h"

namespace {

constexpr double kCycleFallbackDuration = 2.4;  // s, used if clampDuration data is unavailable

}  // namespace

namespace {

constexpr double kBallScalePx = 70.0;
constexpr uint16_t kRgb565White = 0xFFFF;
constexpr uint16_t kRgb565Black = 0x0000;

constexpr double kWinkAutoReturnSec = 1.6;
constexpr double kDizzyAutoReturnSec = 3.4;

// Legacy LOOK_* absolute targets. Bloub's rest neutre gaze looks up-right
// (yaw 28.49, pitch 28.62), so LOOK_LEFT/RIGHT keep that elevation while
// aiming clearly left/right of it, and LOOK_UP/DOWN keep its yaw while aiming
// clearly above/below it. mix=1 overrides the pose direction, wander=0 keeps
// the target absolute (Bloub's pointing mode); natural blinking and body
// float stay active.
constexpr double kLookLeftYaw = -32.0;
constexpr double kLookRightYaw = 56.0;
constexpr double kLookElevationPitch = 28.62;
constexpr double kLookVerticalYaw = 28.49;
constexpr double kLookUpPitch = 44.0;
constexpr double kLookDownPitch = 4.0;

inline bool isSpace(char c) {
    return c == ' ' || c == '\t' || c == '\r' || c == '\n';
}

const char* skipSpaces(const char* p) {
    while (p && *p && isSpace(*p)) ++p;
    return p ? p : "";
}

bool equalsIgnoreCase(const char* a, const char* b) {
    if (!a || !b) return false;
    while (*a && *b) {
        char ca = *a++;
        char cb = *b++;
        if (ca >= 'A' && ca <= 'Z') ca = static_cast<char>(ca - 'A' + 'a');
        if (cb >= 'A' && cb <= 'Z') cb = static_cast<char>(cb - 'A' + 'a');
        if (ca != cb) return false;
    }
    return *a == 0 && *b == 0;
}

size_t readToken(const char*& p, char* out, size_t outSize, bool& overflow) {
    p = skipSpaces(p);
    overflow = false;
    size_t len = 0;
    while (*p && !isSpace(*p)) {
        if (out && outSize > 0) {
            if (len + 1 < outSize) {
                out[len] = *p;
            } else {
                overflow = true;
            }
        }
        ++len;
        ++p;
    }
    if (out && outSize > 0) {
        out[len < outSize ? len : outSize - 1] = 0;
    }
    return len;
}

void* allocMemory(size_t bytes, uint32_t caps, bool& fromCaps) {
    void* p = heap_caps_malloc(bytes, caps);
    fromCaps = (p != nullptr);
    if (!p) {
        p = malloc(bytes);
    }
    return p;
}

void freeMemory(void*& p, bool& fromCaps) {
    if (!p) return;
    if (fromCaps) {
        heap_caps_free(p);
    } else {
        free(p);
    }
    p = nullptr;
    fromCaps = false;
}

}  // namespace

FaceAnimation::FaceAnimation(DisplayManager* display)
    : m_display(display)
    , m_engine(nullptr)
    , m_rasterizer(nullptr)
    , m_engineMem(nullptr)
    , m_rasterMem(nullptr)
    , m_accum(nullptr)
    , m_scratch(nullptr)
    , m_subMask(nullptr)
    , m_engineMemCaps(false)
    , m_rasterMemCaps(false)
    , m_accumCaps(false)
    , m_scratchCaps(false)
    , m_subMaskCaps(false)
    , m_ready(false)
    , m_rasterWidth(0)
    , m_rasterHeight(0)
    , m_lastClockMs(0)
    , m_clockRollovers(0)
    , m_legacyState(FaceState::IDLE)
    , m_usingLegacyPreset(true)
    , m_lookActive(false)
    , m_autoReturnPending(false)
    , m_autoReturnStartSec(0.0)
    , m_autoReturnDurationSec(0.0)
    , m_cycleEnabled(false)
    , m_cycleBlockIndex(0)
    , m_cycleBlockStartSec(0.0)
    , m_simpleFace(nullptr)
    , m_useSimpleFace(true)
{
}

FaceAnimation::~FaceAnimation() {
    releaseResources();
}

bool FaceAnimation::begin() {
    if (m_ready) return true;
    if (!m_display) return false;
    if (!m_display->getFramebuffer()) return false;

    // Always create the lightweight SimpleFace renderer (no heap allocation).
    m_simpleFace = new SimpleFace(m_display);
    if (!m_simpleFace->begin()) {
        delete m_simpleFace;
        m_simpleFace = nullptr;
        return false;
    }

    m_ready = true;

    // Monotonic seconds extended across the 32-bit millis() wrap.
    m_lastClockMs = millis();
    m_clockRollovers = 0;
    const double now = clockSeconds();

    // Start like a fresh engine on idle+neutre using the lightweight renderer.
    m_legacyState = FaceState::IDLE;
    m_usingLegacyPreset = true;
    m_useSimpleFace = true;
    m_lookActive = false;
    m_autoReturnPending = false;
    m_autoReturnStartSec = 0.0;
    m_autoReturnDurationSec = 0.0;
    m_cycleEnabled = false;
    m_cycleBlockIndex = 0;
    m_cycleBlockStartSec = 0.0;

    renderAt(now);
    return true;
}

void FaceAnimation::releaseResources() {
    if (m_rasterizer) {
        m_rasterizer->~Rasterizer();
        m_rasterizer = nullptr;
    }
    if (m_engine) {
        m_engine->~BotEngine();
        m_engine = nullptr;
    }
    if (m_simpleFace) {
        delete m_simpleFace;
        m_simpleFace = nullptr;
    }
    freeMemory(m_subMask, m_subMaskCaps);
    freeMemory(m_scratch, m_scratchCaps);
    freeMemory(m_accum, m_accumCaps);
    freeMemory(m_rasterMem, m_rasterMemCaps);
    freeMemory(m_engineMem, m_engineMemCaps);
    m_ready = false;
    m_rasterWidth = 0;
    m_rasterHeight = 0;
}

double FaceAnimation::clockSeconds() {
    const uint32_t ms = millis();
    if (ms < m_lastClockMs) {
        m_clockRollovers += 0x100000000ULL;
    }
    m_lastClockMs = ms;
    const uint64_t total = m_clockRollovers + static_cast<uint64_t>(ms);
    return static_cast<double>(total) / 1000.0;
}

const char* FaceAnimation::legacyStateName(FaceState state) {
    switch (state) {
        case FaceState::IDLE: return "IDLE";
        case FaceState::BLINK: return "BLINK";
        case FaceState::WINK_LEFT: return "WINK_LEFT";
        case FaceState::WINK_RIGHT: return "WINK_RIGHT";
        case FaceState::DIZZY: return "DIZZY";
        case FaceState::LOOK_LEFT: return "LOOK_LEFT";
        case FaceState::LOOK_RIGHT: return "LOOK_RIGHT";
        case FaceState::LOOK_UP: return "LOOK_UP";
        case FaceState::LOOK_DOWN: return "LOOK_DOWN";
        case FaceState::LISTENING: return "LISTENING";
        case FaceState::THINKING: return "THINKING";
        case FaceState::SPEAKING: return "SPEAKING";
        case FaceState::ERROR: return "ERROR";
    }
    return "IDLE";
}

bool FaceAnimation::legacyStateFromName(const char* name, FaceState& out) {
    static const FaceState states[] = {
        FaceState::IDLE, FaceState::BLINK, FaceState::WINK_LEFT,
        FaceState::WINK_RIGHT, FaceState::DIZZY, FaceState::LOOK_LEFT,
        FaceState::LOOK_RIGHT, FaceState::LOOK_UP, FaceState::LOOK_DOWN,
        FaceState::LISTENING, FaceState::THINKING, FaceState::SPEAKING,
        FaceState::ERROR
    };
    if (!name) return false;
    for (size_t i = 0; i < sizeof(states) / sizeof(states[0]); ++i) {
        if (equalsIgnoreCase(name, legacyStateName(states[i]))) {
            out = states[i];
            return true;
        }
    }
    return false;
}

bloub::StateId FaceAnimation::bloubState() const {
    return m_engine ? m_engine->state() : bloub::StateId::Idle;
}

bloub::ExpressionId FaceAnimation::expression() const {
    if (m_useSimpleFace) return m_simpleFace->expression();
    if (!m_engine) return bloub::ExpressionId::Neutre;
    return m_engine->expression();
}

bool FaceAnimation::blinkHeld() const {
    if (m_useSimpleFace) return m_simpleFace->blinkHeld();
    return m_engine ? m_engine->blinkHeld() : false;
}

uint32_t FaceAnimation::frameRateHintMs(double now) const {
    if (m_useSimpleFace) {
        // Simple face renderer is cheap; always 60 FPS
        return 16;
    }
    if (m_engine) return m_engine->frameRateHintMs(now);
    return 16;
}

const char* FaceAnimation::currentStateName() const {
    if (m_usingLegacyPreset) return legacyStateName(m_legacyState);
    if (m_engine) return bloub::stateName(m_engine->state());
    return "idle";
}

void FaceAnimation::setState(FaceState state) {
    if (!m_engine) return;
    const double now = clockSeconds();
    applyLegacyState(state, now);
}

void FaceAnimation::applyLegacyState(FaceState state, double now) {
    if (m_useSimpleFace) {
        // Use the lightweight simple face renderer
        m_simpleFace->setState(state);

        m_legacyState = state;
        m_usingLegacyPreset = true;
        m_lookActive = false;

        m_autoReturnPending = false;
        m_autoReturnStartSec = 0.0;
        m_autoReturnDurationSec = 0.0;
        if (state == FaceState::WINK_LEFT || state == FaceState::WINK_RIGHT) {
            m_autoReturnPending = true;
            m_autoReturnStartSec = now;
            m_autoReturnDurationSec = kWinkAutoReturnSec;
        } else if (state == FaceState::DIZZY) {
            m_autoReturnPending = true;
            m_autoReturnStartSec = now;
            m_autoReturnDurationSec = kDizzyAutoReturnSec;
        }
        return;
    }

    if (!m_engine) return;

    bloub::StateId target = bloub::StateId::Idle;
    bool mirror = false;
    bool holdBlink = false;
    bool setExpr = false;
    bloub::ExpressionId expr = bloub::ExpressionId::Neutre;
    bool setLook = false;
    double lookYaw = 0.0;
    double lookPitch = 0.0;

    switch (state) {
        case FaceState::IDLE:
            target = bloub::StateId::Idle;
            setExpr = true;
            expr = bloub::ExpressionId::Neutre;
            break;
        case FaceState::BLINK:
            target = bloub::StateId::Idle;
            holdBlink = true;
            break;
        case FaceState::WINK_LEFT:
            target = bloub::StateId::Wink;
            mirror = true;
            break;
        case FaceState::WINK_RIGHT:
            target = bloub::StateId::Wink;
            mirror = false;
            break;
        case FaceState::DIZZY:
            target = bloub::StateId::Orbit;
            break;
        case FaceState::LOOK_LEFT:
            target = bloub::StateId::Idle;
            setLook = true;
            lookYaw = kLookLeftYaw;
            lookPitch = kLookElevationPitch;
            break;
        case FaceState::LOOK_RIGHT:
            target = bloub::StateId::Idle;
            setLook = true;
            lookYaw = kLookRightYaw;
            lookPitch = kLookElevationPitch;
            break;
        case FaceState::LOOK_UP:
            target = bloub::StateId::Idle;
            setLook = true;
            lookYaw = kLookVerticalYaw;
            lookPitch = kLookUpPitch;
            break;
        case FaceState::LOOK_DOWN:
            target = bloub::StateId::Idle;
            setLook = true;
            lookYaw = kLookVerticalYaw;
            lookPitch = kLookDownPitch;
            break;
        case FaceState::LISTENING:
            target = bloub::StateId::Idle;
            setExpr = true;
            expr = bloub::ExpressionId::Attentif;
            break;
        case FaceState::THINKING:
            target = bloub::StateId::Thinking;
            break;
        case FaceState::SPEAKING:
            target = bloub::StateId::Idle;
            setExpr = true;
            expr = bloub::ExpressionId::Heureux;
            break;
        case FaceState::ERROR:
            target = bloub::StateId::Alert;
            break;
    }

    if (setExpr) {
        m_engine->setExpression(expr, now);
    }

    if (setLook) {
        bloub::Look look;
        look.yaw = lookYaw;
        look.pitch = lookPitch;
        look.mix = 1.0;
        look.spin = 0.0;
        look.wander = 0.0;
        m_engine->setLook(look, now);
        m_lookActive = true;
    } else if (m_lookActive) {
        m_engine->clearLook(now);
        m_lookActive = false;
    }

    m_engine->setState(target, now, mirror);
    m_engine->setBlinkHold(holdBlink, now);

    m_legacyState = state;
    m_usingLegacyPreset = true;
    m_cycleEnabled = false;
    m_autoReturnPending = false;
    m_autoReturnStartSec = 0.0;
    m_autoReturnDurationSec = 0.0;
    if (state == FaceState::WINK_LEFT || state == FaceState::WINK_RIGHT) {
        m_autoReturnPending = true;
        m_autoReturnStartSec = now;
        m_autoReturnDurationSec = kWinkAutoReturnSec;
    } else if (state == FaceState::DIZZY) {
        m_autoReturnPending = true;
        m_autoReturnStartSec = now;
        m_autoReturnDurationSec = kDizzyAutoReturnSec;
    }
}

void FaceAnimation::setBloubState(bloub::StateId state, bool mirror) {
    if (static_cast<int>(state) < 0 ||
        static_cast<int>(state) >= static_cast<int>(bloub::StateId::Count)) {
        return;
    }
    const double now = clockSeconds();

    // Ensure Bloub engine is allocated when switching to catalog states
    if (!m_engine) {
        ensureEngineAllocated(now);
    }
    if (!m_engine) return;

    if (m_lookActive) {
        m_engine->clearLook(now);
        m_lookActive = false;
    }
    m_engine->setState(state, now, mirror);
    m_engine->setBlinkHold(false, now);
    m_autoReturnPending = false;
    m_autoReturnStartSec = 0.0;
    m_autoReturnDurationSec = 0.0;
    m_usingLegacyPreset = false;
    m_cycleEnabled = false;
    m_useSimpleFace = false;
}

void FaceAnimation::setExpression(bloub::ExpressionId expression) {
    if (m_useSimpleFace) {
        m_simpleFace->setExpression(expression);
        return;
    }
    if (!m_engine) return;
    if (static_cast<int>(expression) < 0 ||
        static_cast<int>(expression) >= static_cast<int>(bloub::ExpressionId::Count)) {
        return;
    }
    m_engine->setExpression(expression, clockSeconds());
}

void FaceAnimation::ensureEngineAllocated(double now) {
    if (m_engine) return;

    int width = m_display->width();
    int height = m_display->height();
    if (width > bloub::Rasterizer::kMaxWidth) width = bloub::Rasterizer::kMaxWidth;
    if (height > bloub::Rasterizer::kMaxHeight) height = bloub::Rasterizer::kMaxHeight;
    if (width <= 0 || height <= 0) return;

    const size_t bufferBytes = bloub::Rasterizer::bufferBytes(width, height);
    const size_t subMaskBytes = bloub::Rasterizer::subMaskBytes(width, height);

    m_engineMem = allocMemory(sizeof(bloub::BotEngine),
                              MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT, m_engineMemCaps);
    m_rasterMem = allocMemory(sizeof(bloub::Rasterizer),
                              MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT, m_rasterMemCaps);
    m_accum = static_cast<uint8_t*>(allocMemory(
        bufferBytes, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT, m_accumCaps));
    m_scratch = static_cast<uint8_t*>(allocMemory(
        bufferBytes, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT, m_scratchCaps));
    m_subMask = static_cast<uint8_t*>(allocMemory(
        subMaskBytes, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT, m_subMaskCaps));

    if (!m_engineMem || !m_rasterMem || !m_accum || !m_scratch || !m_subMask) {
        releaseResources();
        return;
    }

    m_engine = new (m_engineMem) bloub::BotEngine(
        kBallScalePx, bloub::StateId::Idle, bloub::ExpressionId::Neutre);
    m_rasterizer = new (m_rasterMem) bloub::Rasterizer(
        m_accum, m_scratch, m_subMask, width, height);
    m_rasterWidth = m_rasterizer->width();
    m_rasterHeight = m_rasterizer->height();

    // Initialize engine state to match current legacy state
    m_engine->reset(bloub::StateId::Idle, now, false);
}

void FaceAnimation::setCycleEnabled(bool enabled) {
    if (!m_engine) return;
    if (enabled == m_cycleEnabled) return;
    const double now = clockSeconds();
    m_cycleEnabled = enabled;
    if (enabled) {
        m_cycleBlockIndex = 0;
        m_cycleBlockStartSec = now;
        const bloub::CycleBlock* blocks = bloub::defaultCycleBlocks();
        int count = bloub::defaultCycleCount();
        if (count > 0) {
            const bloub::CycleBlock& b = blocks[0];
            m_engine->setState(b.state, now, false);
        }
        m_usingLegacyPreset = false;
        m_autoReturnPending = false;
        m_autoReturnStartSec = 0.0;
        m_autoReturnDurationSec = 0.0;
    }
}

bool FaceAnimation::applyCommand(const char* command) {
    if (!m_engine || !command) return false;

    const char* p = skipSpaces(command);
    if (!*p) return false;

    char first[32];
    bool overflowFirst = false;
    readToken(p, first, sizeof(first), overflowFirst);
    if (overflowFirst) return false;

    if (equalsIgnoreCase(first, "STATE") || equalsIgnoreCase(first, "SET") ||
        equalsIgnoreCase(first, "EXPR") || equalsIgnoreCase(first, "EXPRESSION")) {
        char second[32];
        bool overflowSecond = false;
        const size_t secondLen = readToken(p, second, sizeof(second), overflowSecond);
        if (secondLen == 0 || overflowSecond) return false;
        if (*skipSpaces(p) != 0) return false;

        if (equalsIgnoreCase(first, "EXPR") || equalsIgnoreCase(first, "EXPRESSION")) {
            bloub::ExpressionId expression;
            if (!bloub::expressionIdFromName(second, expression)) return false;
            setExpression(expression);
            return true;
        }

        FaceState legacy;
        if (legacyStateFromName(second, legacy)) {
            setState(legacy);
            return true;
        }
        bloub::StateId state;
        if (bloub::stateIdFromName(second, state)) {
            setBloubState(state, false);
            return true;
        }
        return false;
    }

    if (*skipSpaces(p) != 0) return false;

    FaceState legacy;
    if (legacyStateFromName(first, legacy)) {
        setState(legacy);
        return true;
    }
    bloub::StateId state;
    if (bloub::stateIdFromName(first, state)) {
        setBloubState(state, false);
        return true;
    }
    bloub::ExpressionId expression;
    if (bloub::expressionIdFromName(first, expression)) {
        setExpression(expression);
        return true;
    }
    return false;
}

void FaceAnimation::advanceCycle(double now) {
    if (!m_cycleEnabled || !m_engine) return;

    const bloub::CycleBlock* blocks = bloub::defaultCycleBlocks();
    int count = bloub::defaultCycleCount();
    if (count <= 0) return;

    double total = bloub::totalDuration(blocks, count);
    if (total <= 0.0) return;

    // Wrap time into the cycle.
    double wrapped = now - m_cycleBlockStartSec;
    while (wrapped >= total) wrapped -= total;

    int index = 0;
    double elapsed = 0.0;
    bloub::blockAt(blocks, count, wrapped, index, elapsed);

    // If we advanced to a new block, set the state.
    if (index != m_cycleBlockIndex) {
        m_cycleBlockIndex = index;
        m_cycleBlockStartSec = now - elapsed;
        const bloub::CycleBlock& b = blocks[index];
        m_engine->setState(b.state, now - elapsed, false);
        m_usingLegacyPreset = false;
        m_autoReturnPending = false;
        m_autoReturnStartSec = 0.0;
        m_autoReturnDurationSec = 0.0;
    }
}

void FaceAnimation::update() {
    if (!m_ready) return;
    const double now = clockSeconds();

    if (m_cycleEnabled) {
        advanceCycle(now);
    } else if (m_autoReturnPending &&
               (now - m_autoReturnStartSec) >= m_autoReturnDurationSec) {
        applyLegacyState(FaceState::IDLE, now);
    }
    renderAt(now);
}

void FaceAnimation::render() {
    if (!m_ready) return;
    renderAt(clockSeconds());
}

void FaceAnimation::renderAt(double now) {
    if (!m_ready || !m_display) return;
    uint16_t* framebuffer = m_display->getFramebuffer();
    if (!framebuffer) return;

    const uint32_t t0 = micros();

    if (m_useSimpleFace) {
        m_simpleFace->renderAt(now);
    } else {
        if (!m_engine || !m_rasterizer) return;

        const bloub::BotFrame& frame = m_engine->sample(now);

        // Reduce arc supersampling for simple states to save CPU.
        // Orbit has 6 overlapping rings → keep 4x4. Play/comet/swirl have
        // 3-4 arcs → 2x2 is sufficient. All other states have no arcs.
        bloub::StateId st = m_engine->state();
        if (st == bloub::StateId::Orbit) {
            m_rasterizer->setArcSamplesPerAxis(4);
        } else {
            m_rasterizer->setArcSamplesPerAxis(2);
        }

        m_rasterizer->render(frame, m_engine->scale());
        m_rasterizer->writeRgb565(framebuffer, m_display->width(),
                                  kRgb565White, kRgb565Black);
    }

    const uint32_t t1 = micros();

    Serial.print(F("FACE_TIMING total="));
    Serial.print(t1 - t0);
    Serial.println(F("us"));
}
