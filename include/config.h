#pragma once

#include <Arduino.h>

// ============================================================================
// BLE Identity & GATT UUIDs
// ============================================================================
#define BLE_DEVICE_NAME       "ESP32-MOTO-KEY"
#define BLE_SERVICE_UUID      "a8f20001-3b7c-4d9a-9f1e-8c6b5d4e3a20"
#define CHAR_CHALLENGE_UUID   "a8f20002-3b7c-4d9a-9f1e-8c6b5d4e3a20"
#define CHAR_COMMAND_UUID     "a8f20003-3b7c-4d9a-9f1e-8c6b5d4e3a20"
#define CHAR_STATUS_UUID      "a8f20004-3b7c-4d9a-9f1e-8c6b5d4e3a20"

// ============================================================================
// GPIO Mapping (Avoids strapping pins GPIO 0, 2, 12, 15 for critical relays)
// ============================================================================
constexpr uint8_t PIN_RELAY_IGNITION = 26;  // Relay 1: Main ignition / ACC
constexpr uint8_t PIN_RELAY_STARTER  = 27;  // Relay 2: Starter motor switch
constexpr uint8_t PIN_RELAY_HAZARD   = 25;  // Relay 3: Turn signals / horn (Find Bike)
constexpr uint8_t PIN_BUZZER         = 33;  // Piezo buzzer feedback
constexpr uint8_t PIN_STATUS_LED     = 2;   // On-board status LED

constexpr uint8_t PIN_EMERGENCY_BTN  = 32;  // Physical backup button (active LOW, INPUT_PULLUP)
constexpr uint8_t PIN_ENGINE_SENSE   = 35;  // Engine running sense (input-only, active LOW via optocoupler)
constexpr uint8_t PIN_VBAT_ADC       = 34;  // Battery voltage divider ADC (input-only)

// ============================================================================
// Relay & Sensor Polarity
// ============================================================================
// Set to 1 for standard Active-LOW optocoupler relay modules, 0 for Active-HIGH
#define RELAY_ACTIVE_LOW 1

#if RELAY_ACTIVE_LOW
  constexpr uint8_t RELAY_ON  = LOW;
  constexpr uint8_t RELAY_OFF = HIGH;
#else
  constexpr uint8_t RELAY_ON  = HIGH;
  constexpr uint8_t RELAY_OFF = LOW;
#endif

// Set to 1 if PIN_ENGINE_SENSE pulls LOW when engine/alternator is running
#define ENGINE_SENSE_ACTIVE_LOW 1

// Voltage divider ratio: (R_top + R_bottom) / R_bottom, e.g., (47k + 10k) / 10k = 5.7
constexpr float VBAT_DIVIDER_RATIO   = 5.70f;
constexpr float VBAT_ADC_CALIBRATION = 1.00f;
constexpr float VBAT_LOW_THRESHOLD   = 11.6f;

// ============================================================================
// Security & Anti-Brute-Force
// ============================================================================
constexpr char     DEFAULT_PIN[]       = "123456";
constexpr size_t   NONCE_LEN           = 16;
constexpr size_t   HMAC_LEN            = 32;
constexpr size_t   MIN_PIN_LEN         = 4;
constexpr size_t   MAX_PIN_LEN         = 12;
constexpr uint8_t  MAX_FAILED_ATTEMPTS = 5;
constexpr uint32_t LOCKOUT_DURATION_MS = 30000;

// ============================================================================
// Safety, Starter & Proximity Timing
// ============================================================================
constexpr uint32_t STARTER_PULSE_MS        = 750;    // Max starter press duration
constexpr uint32_t STARTER_COOLDOWN_MS     = 3000;   // Min gap between starter pulses
constexpr uint8_t  FIND_BIKE_PULSES        = 3;
constexpr uint32_t FIND_BIKE_ON_MS         = 180;
constexpr uint32_t FIND_BIKE_OFF_MS        = 180;

constexpr int8_t   DEFAULT_PROX_UNLOCK_RSSI = -62;   // Unlock when average RSSI >= -62 dBm
constexpr int8_t   DEFAULT_PROX_LOCK_RSSI   = -82;   // Lock when average RSSI <= -82 dBm
constexpr uint32_t PROX_RSSI_INTERVAL_MS    = 1000;  // Sample RSSI every 1s while connected
constexpr uint32_t PROX_FAR_HOLD_MS         = 6000;  // Must stay far for 6s before auto-lock
constexpr uint32_t PROX_DISCONNECT_GRACE_MS = 12000; // Grace period after BLE disconnect
constexpr uint8_t  PROX_RSSI_WINDOW         = 4;     // Moving average window size
