#include "moto_controller.h"

void MotoController::begin() {
    // Write safe OFF levels before configuring OUTPUT to minimize boot glitches
    digitalWrite(PIN_RELAY_IGNITION, RELAY_OFF);
    digitalWrite(PIN_RELAY_STARTER, RELAY_OFF);
    digitalWrite(PIN_RELAY_HAZARD, RELAY_OFF);
    digitalWrite(PIN_BUZZER, LOW);
    digitalWrite(PIN_STATUS_LED, LOW);

    pinMode(PIN_RELAY_IGNITION, OUTPUT);
    pinMode(PIN_RELAY_STARTER, OUTPUT);
    pinMode(PIN_RELAY_HAZARD, OUTPUT);
    pinMode(PIN_BUZZER, OUTPUT);
    pinMode(PIN_STATUS_LED, OUTPUT);

    pinMode(PIN_EMERGENCY_BTN, INPUT_PULLUP);
    pinMode(PIN_ENGINE_SENSE, INPUT);
    pinMode(PIN_VBAT_ADC, INPUT);

    analogReadResolution(12);
    sampleSensors();
    beep(1, 90, 50);
    emitEvent("READY");
}

void MotoController::setIgnitionRelay(bool on) {
    _ignitionOn = on;
    digitalWrite(PIN_RELAY_IGNITION, on ? RELAY_ON : RELAY_OFF);
}

void MotoController::setStarterRelay(bool on) {
    _starterActive = on;
    digitalWrite(PIN_RELAY_STARTER, on ? RELAY_ON : RELAY_OFF);
}

void MotoController::setHazardRelay(bool on) {
    _hazardPinState = on;
    digitalWrite(PIN_RELAY_HAZARD, on ? RELAY_ON : RELAY_OFF);
}

void MotoController::setBuzzer(bool on) {
    _beepPinState = on;
    digitalWrite(PIN_BUZZER, on ? HIGH : LOW);
}

void MotoController::emitEvent(const char* evt) {
    strlcpy(_lastEvent, evt, sizeof(_lastEvent));
    if (_onStateChange) {
        _onStateChange(_lastEvent);
    }
}

bool MotoController::unlock(const char* reason) {
    if (_unlocked) {
        return true;
    }
    _unlocked = true;
    setIgnitionRelay(true);
    beep(2, 65, 65);
    emitEvent(reason ? reason : "UNLOCKED");
    return true;
}

bool MotoController::lock(bool isAutoLock, const char* reason) {
    // Safety interlock: NEVER cut ignition automatically while the engine is running
    if (isAutoLock && _engineRunning) {
        emitEvent("LOCK_BLOCKED_ENG");
        return false;
    }

    // Also ensure starter is never stuck ON when locking
    if (_starterActive) {
        setStarterRelay(false);
    }

    if (!_unlocked && !_ignitionOn) {
        return true;
    }

    _unlocked = false;
    setIgnitionRelay(false);
    beep(1, 160, 50);
    emitEvent(reason ? reason : "LOCKED");
    return true;
}

bool MotoController::triggerStarter() {
    uint32_t now = millis();
    if (!_unlocked || !_ignitionOn) {
        emitEvent("START_DENIED_LOCK");
        return false;
    }
    if (_starterActive || static_cast<int32_t>(now - _starterCooldownUntilMs) < 0) {
        emitEvent("START_COOLDOWN");
        return false;
    }

    setStarterRelay(true);
    _starterEndMs = now + STARTER_PULSE_MS;
    _starterCooldownUntilMs = now + STARTER_PULSE_MS + STARTER_COOLDOWN_MS;
    emitEvent("STARTER_ON");
    return true;
}

void MotoController::triggerFindBike() {
    _hazardRemainingPulses = FIND_BIKE_PULSES * 2;
    setHazardRelay(true);
    _hazardRemainingPulses--;
    _hazardNextToggleMs = millis() + FIND_BIKE_ON_MS;
    beep(3, 80, 80);
    emitEvent("FIND_BIKE");
}

void MotoController::beep(uint8_t count, uint16_t onMs, uint16_t offMs) {
    if (count == 0) return;
    _beepOnMs = onMs;
    _beepOffMs = offMs;
    _beepRemaining = count * 2;
    setBuzzer(true);
    _beepRemaining--;
    _beepNextToggleMs = millis() + _beepOnMs;
}

void MotoController::sampleSensors() {
    uint32_t now = millis();
    if (now - _lastSensorsMs < 250) {
        return;
    }
    _lastSensorsMs = now;

    int rawSense = digitalRead(PIN_ENGINE_SENSE);
#if ENGINE_SENSE_ACTIVE_LOW
    _engineRunning = (rawSense == LOW);
#else
    _engineRunning = (rawSense == HIGH);
#endif

    // Average 4 ADC samples using ESP32 calibrated millivolts
    uint32_t mvSum = 0;
    for (int i = 0; i < 4; ++i) {
        mvSum += analogReadMilliVolts(PIN_VBAT_ADC);
    }
    float pinVolts = (mvSum / 4.0f) / 1000.0f;
    _batteryVoltage = pinVolts * VBAT_DIVIDER_RATIO * VBAT_ADC_CALIBRATION;
}

void MotoController::updateStarter() {
    if (_starterActive && static_cast<int32_t>(millis() - _starterEndMs) >= 0) {
        setStarterRelay(false);
        emitEvent("STARTER_OFF");
    }
}

void MotoController::updateHazard() {
    if (_hazardRemainingPulses == 0) return;
    uint32_t now = millis();
    if (static_cast<int32_t>(now - _hazardNextToggleMs) >= 0) {
        bool nextState = !_hazardPinState;
        setHazardRelay(nextState);
        _hazardRemainingPulses--;
        _hazardNextToggleMs = now + (nextState ? FIND_BIKE_ON_MS : FIND_BIKE_OFF_MS);
    }
}

void MotoController::updateBuzzer() {
    if (_beepRemaining == 0) return;
    uint32_t now = millis();
    if (static_cast<int32_t>(now - _beepNextToggleMs) >= 0) {
        bool nextState = !_beepPinState;
        setBuzzer(nextState);
        _beepRemaining--;
        _beepNextToggleMs = now + (nextState ? _beepOnMs : _beepOffMs);
    }
}

void MotoController::updateButton() {
    bool reading = digitalRead(PIN_EMERGENCY_BTN);
    uint32_t now = millis();

    if (_lastBtnState == HIGH && reading == LOW) {
        _btnPressStartMs = now;
        _btnLongPressHandled = false;
    } else if (reading == LOW && !_btnLongPressHandled && (now - _btnPressStartMs >= 2500)) {
        // Long press 2.5s: emergency lock when stopped (or unlock test if desired)
        _btnLongPressHandled = true;
        if (_unlocked) {
            lock(false, "BTN_LOCK");
        } else {
            triggerFindBike();
        }
    }
    _lastBtnState = reading;
}

void MotoController::updateStatusLed() {
    uint32_t now = millis();
    uint32_t period = _unlocked ? 1000 : 200;
    if (_unlocked) {
        if (!_ledState) {
            _ledState = true;
            digitalWrite(PIN_STATUS_LED, HIGH);
        }
    } else {
        // Brief heartbeat blink every 1.5s when locked
        uint32_t interval = _ledState ? 80 : 1500;
        if (now - _lastLedMs >= interval) {
            _lastLedMs = now;
            _ledState = !_ledState;
            digitalWrite(PIN_STATUS_LED, _ledState ? HIGH : LOW);
        }
    }
    (void)period;
}

void MotoController::update() {
    sampleSensors();
    updateStarter();
    updateHazard();
    updateBuzzer();
    updateButton();
    updateStatusLed();
}
