#include "security.h"
#include <Preferences.h>
#include <esp_random.h>
#include <mbedtls/md.h>

namespace {
constexpr char NVS_NAMESPACE[] = "motokey";
constexpr char KEY_PIN[]       = "pin";
constexpr char KEY_PROX_EN[]   = "prox_en";
constexpr char KEY_PROX_UNL[]  = "prox_unl";
constexpr char KEY_PROX_LCK[]  = "prox_lck";
}  // namespace

void SecurityManager::begin() {
    Preferences prefs;
    prefs.begin(NVS_NAMESPACE, true);
    _pin = prefs.getString(KEY_PIN, DEFAULT_PIN);
    prefs.end();

    if (_pin.length() < MIN_PIN_LEN || _pin.length() > MAX_PIN_LEN) {
        _pin = DEFAULT_PIN;
    }
    rotateNonce();
}

void SecurityManager::rotateNonce() {
    esp_fill_random(_nonce, NONCE_LEN);
}

bool SecurityManager::isLockedOut() const {
    if (_lockoutUntilMs == 0) {
        return false;
    }
    return static_cast<int32_t>(millis() - _lockoutUntilMs) < 0;
}

uint32_t SecurityManager::lockoutRemainingMs() const {
    if (!isLockedOut()) {
        return 0;
    }
    return _lockoutUntilMs - millis();
}

bool SecurityManager::computeHmac(const uint8_t* msg, size_t msgLen, uint8_t outHmac[HMAC_LEN]) const {
    const mbedtls_md_info_t* info = mbedtls_md_info_from_type(MBEDTLS_MD_SHA256);
    if (!info) {
        return false;
    }

    // RFC 2104 HMAC-SHA256 using mbedtls_md_* (compatible with MbedTLS 4.0 / TF-PSA-Crypto)
    constexpr size_t BLOCK_SIZE = 64;
    uint8_t keyBlock[BLOCK_SIZE] = {0};
    const uint8_t* keyPtr = reinterpret_cast<const uint8_t*>(_pin.c_str());
    size_t keyLen = _pin.length();

    mbedtls_md_context_t ctx;
    mbedtls_md_init(&ctx);
    if (mbedtls_md_setup(&ctx, info, 0) != 0) {
        mbedtls_md_free(&ctx);
        return false;
    }

    int rc = 0;
    if (keyLen > BLOCK_SIZE) {
        rc = mbedtls_md_starts(&ctx);
        if (rc == 0) rc = mbedtls_md_update(&ctx, keyPtr, keyLen);
        if (rc == 0) rc = mbedtls_md_finish(&ctx, keyBlock);
    } else {
        memcpy(keyBlock, keyPtr, keyLen);
    }

    uint8_t ipad[BLOCK_SIZE];
    uint8_t opad[BLOCK_SIZE];
    for (size_t i = 0; i < BLOCK_SIZE; ++i) {
        ipad[i] = keyBlock[i] ^ 0x36;
        opad[i] = keyBlock[i] ^ 0x5C;
    }

    uint8_t innerHash[HMAC_LEN] = {0};
    if (rc == 0) rc = mbedtls_md_starts(&ctx);
    if (rc == 0) rc = mbedtls_md_update(&ctx, ipad, BLOCK_SIZE);
    if (rc == 0) rc = mbedtls_md_update(&ctx, _nonce, NONCE_LEN);
    if (rc == 0 && msgLen > 0) rc = mbedtls_md_update(&ctx, msg, msgLen);
    if (rc == 0) rc = mbedtls_md_finish(&ctx, innerHash);

    if (rc == 0) rc = mbedtls_md_starts(&ctx);
    if (rc == 0) rc = mbedtls_md_update(&ctx, opad, BLOCK_SIZE);
    if (rc == 0) rc = mbedtls_md_update(&ctx, innerHash, HMAC_LEN);
    if (rc == 0) rc = mbedtls_md_finish(&ctx, outHmac);

    mbedtls_md_free(&ctx);
    return rc == 0;
}

bool SecurityManager::constantTimeEquals(const uint8_t* a, const uint8_t* b, size_t len) {
    uint8_t diff = 0;
    for (size_t i = 0; i < len; ++i) {
        diff |= (a[i] ^ b[i]);
    }
    return diff == 0;
}

AuthResult SecurityManager::verifyCommand(const uint8_t* payload, size_t payloadLen, const uint8_t* providedHmac) {
    if (isLockedOut()) {
        return AuthResult::LOCKED_OUT;
    }
    if (!payload || payloadLen == 0 || !providedHmac) {
        return AuthResult::INVALID_FORMAT;
    }

    uint8_t expected[HMAC_LEN] = {0};
    if (!computeHmac(payload, payloadLen, expected)) {
        return AuthResult::INVALID_FORMAT;
    }

    bool valid = constantTimeEquals(expected, providedHmac, HMAC_LEN);
    // Always rotate nonce after a verification attempt to prevent replay
    rotateNonce();

    if (!valid) {
        _failedAttempts++;
        if (_failedAttempts >= MAX_FAILED_ATTEMPTS) {
            _lockoutUntilMs = millis() + LOCKOUT_DURATION_MS;
            _failedAttempts = 0;
        }
        return AuthResult::INVALID_HMAC;
    }

    _failedAttempts = 0;
    _lockoutUntilMs = 0;
    return AuthResult::OK;
}

bool SecurityManager::setPin(const char* newPin, size_t len) {
    if (!newPin || len < MIN_PIN_LEN || len > MAX_PIN_LEN) {
        return false;
    }
    for (size_t i = 0; i < len; ++i) {
        if (newPin[i] < 0x20 || newPin[i] > 0x7E) {
            return false;
        }
    }

    String updated;
    updated.reserve(len);
    for (size_t i = 0; i < len; ++i) {
        updated += newPin[i];
    }

    Preferences prefs;
    if (!prefs.begin(NVS_NAMESPACE, false)) {
        return false;
    }
    prefs.putString(KEY_PIN, updated);
    prefs.end();

    _pin = updated;
    return true;
}

String SecurityManager::getPinHint() const {
    return String(_pin.length()) + " chars";
}

void SecurityManager::loadProximityConfig(bool& enabled, int8_t& unlockRssi, int8_t& lockRssi) {
    Preferences prefs;
    prefs.begin(NVS_NAMESPACE, true);
    enabled    = prefs.getBool(KEY_PROX_EN, false);
    unlockRssi = prefs.getChar(KEY_PROX_UNL, DEFAULT_PROX_UNLOCK_RSSI);
    lockRssi   = prefs.getChar(KEY_PROX_LCK, DEFAULT_PROX_LOCK_RSSI);
    prefs.end();
}

void SecurityManager::saveProximityConfig(bool enabled, int8_t unlockRssi, int8_t lockRssi) {
    Preferences prefs;
    if (!prefs.begin(NVS_NAMESPACE, false)) {
        return;
    }
    prefs.putBool(KEY_PROX_EN, enabled);
    prefs.putChar(KEY_PROX_UNL, unlockRssi);
    prefs.putChar(KEY_PROX_LCK, lockRssi);
    prefs.end();
}
