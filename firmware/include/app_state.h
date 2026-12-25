#ifndef APP_STATE_H
#define APP_STATE_H>

#include <cstdint>

/**
 * AppState - Central application state management
 * Tracks the robot's current mode and system status.
 */
class AppState {
public:
    enum class SystemMode : uint8_t {
        INITIALIZING,
        IDLE,
        LISTENING,
        THINKING,
        SPEAKING,
        ERROR
    };

    AppState();

    SystemMode getMode() const;
    void setMode(SystemMode mode);

    bool isWiFiConnected() const;
    void setWiFiConnected(bool connected);

    bool isRecording() const;
    void setRecording(bool recording);

    uint32_t getUptimeMs() const;

private:
    SystemMode m_mode;
    bool m_wifi_connected;
    bool m_recording;
    uint32_t m_start_time_ms;
};

#endif // APP_STATE_H
