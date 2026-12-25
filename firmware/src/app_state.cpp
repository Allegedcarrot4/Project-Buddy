#include "app_state.h"

AppState::AppState()
    : m_mode(SystemMode::INITIALIZING)
    , m_wifi_connected(false)
    , m_recording(false)
    , m_start_time_ms(millis())
{
}

AppState::SystemMode AppState::getMode() const {
    return m_mode;
}

void AppState::setMode(SystemMode mode) {
    m_mode = mode;
}

bool AppState::isWiFiConnected() const {
    return m_wifi_connected;
}

void AppState::setWiFiConnected(bool connected) {
    m_wifi_connected = connected;
}

bool AppState::isRecording() const {
    return m_recording;
}

void AppState::setRecording(bool recording) {
    m_recording = recording;
}

uint32_t AppState::getUptimeMs() const {
    return millis() - m_start_time_ms;
}
