#pragma once

#include <Arduino.h>
#include "config.h"

enum class AuthResult : uint8_t {
    OK = 0,
    INVALID_FORMAT,
    INVALID_HMAC,
    LOCKED_OUT
};

class SecurityManager {
public:
    void begin();

    // Generates a new 16-byte random challenge nonce
    void rotateNonce();
    const uint8_t* getNonce() const { return _nonce; }

    // Verifies HMAC-SHA256(key=storedPin, msg = nonce || payload[0..payloadLen-1])
    AuthResult verifyCommand(const uint8_t* payload, size_t payloadLen, const uint8_t* providedHmac);

    // Persists a new PIN (4..12 ASCII chars) to NVS
    bool setPin(const char* newPin, size_t len);
    String getPinHint() const;

    // Proximity config persistence
    void loadProximityConfig(bool& enabled, int8_t& unlockRssi, int8_t& lockRssi);
    void saveProximityConfig(bool enabled, int8_t unlockRssi, int8_t lockRssi);

    bool isLockedOut() const;
    uint32_t lockoutRemainingMs() const;
    uint8_t failedAttempts() const { return _failedAttempts; }

private:
    uint8_t _nonce[NONCE_LEN] = {0};
    String _pin;
    uint8_t _failedAttempts = 0;
    uint32_t _lockoutUntilMs = 0;

    bool computeHmac(const uint8_t* msg, size_t msgLen, uint8_t outHmac[HMAC_LEN]) const;
    static bool constantTimeEquals(const uint8_t* a, const uint8_t* b, size_t len);
};
