#pragma once

#include <Arduino.h>
#include "config.h"

class MotoController {
public:
    void begin();
    void update();

    // Primary vehicle controls
    bool unlock(const char* reason = "CMD");
    bool lock(bool isAutoLock = false, const char* reason = "CMD");
    bool triggerStarter();
    void triggerFindBike();

    // Feedback buzzer beep (non-blocking)
    void beep(uint8_t count, uint16_t onMs = 70, uint16_t offMs = 70);

    // State queries
    bool isUnlocked() const { return _unlocked; }
    bool isIgnitionOn() const { return _ignitionOn; }
    bool isStarterActive() const { return _starterActive; }
    bool isEngineRunning() const { return _engineRunning; }
    float getBatteryVoltage() const { return _batteryVoltage; }
    bool isLowBattery() const { return _batteryVoltage > 3.0f && _batteryVoltage < VBAT_LOW_THRESHOLD; }
    const char* getLastEvent() const { return _lastEvent; }

    // Callback when state changes significantly (e.g. to notify BLE clients)
    using StateChangeCallback = void (*)(const char* eventName);
    void setStateChangeCallback(StateChangeCallback cb) { _onStateChange = cb; }

private:
    bool _unlocked = false;
    bool _ignitionOn = false;
    bool _engineRunning = false;
    float _batteryVoltage = 0.0f;

    // Non-blocking starter state
    bool _starterActive = false;
    uint32_t _starterEndMs = 0;
    uint32_t _starterCooldownUntilMs = 0;

    // Non-blocking Find-Bike hazard pulses
    uint8_t _hazardRemainingPulses = 0;
    bool _hazardPinState = false;
    uint32_t _hazardNextToggleMs = 0;

    // Non-blocking Buzzer pulses
    uint8_t _beepRemaining = 0;
    bool _beepPinState = false;
    uint16_t _beepOnMs = 70;
    uint16_t _beepOffMs = 70;
    uint32_t _beepNextToggleMs = 0;

    // Emergency physical button debounce
    bool _lastBtnState = HIGH;
    uint32_t _btnPressStartMs = 0;
    bool _btnLongPressHandled = false;

    uint32_t _lastSensorsMs = 0;
    uint32_t _lastLedMs = 0;
    bool _ledState = false;

    char _lastEvent[32] = "BOOT";
    StateChangeCallback _onStateChange = nullptr;

    void setIgnitionRelay(bool on);
    void setStarterRelay(bool on);
    void setHazardRelay(bool on);
    void setBuzzer(bool on);

    void sampleSensors();
    void updateStarter();
    void updateHazard();
    void updateBuzzer();
    void updateButton();
    void updateStatusLed();
    void emitEvent(const char* evt);
};
