#include "ble_service.h"

MotoBleService::MotoBleService(SecurityManager& sec, MotoController& moto)
    : _sec(sec), _moto(moto) {}

void MotoBleService::begin() {
    _cmdQueue = xQueueCreate(8, sizeof(CmdPacket));
    _sec.loadProximityConfig(_proxEnabled, _proxUnlockRssi, _proxLockRssi);

    NimBLEDevice::init(BLE_DEVICE_NAME);
    NimBLEDevice::setPower(ESP_PWR_LVL_P9);
    NimBLEDevice::setMTU(185);

    _pServer = NimBLEDevice::createServer();
    _pServer->setCallbacks(this, false);
    _pServer->advertiseOnDisconnect(true);

    NimBLEService* pService = _pServer->createService(BLE_SERVICE_UUID);

    _pChallengeChar = pService->createCharacteristic(
        CHAR_CHALLENGE_UUID,
        NIMBLE_PROPERTY::READ | NIMBLE_PROPERTY::NOTIFY
    );

    _pCommandChar = pService->createCharacteristic(
        CHAR_COMMAND_UUID,
        NIMBLE_PROPERTY::WRITE | NIMBLE_PROPERTY::WRITE_NR
    );
    _pCommandChar->setCallbacks(this);

    _pStatusChar = pService->createCharacteristic(
        CHAR_STATUS_UUID,
        NIMBLE_PROPERTY::READ | NIMBLE_PROPERTY::NOTIFY
    );

    pushChallenge(false);
    _pStatusChar->setValue(buildStatusJson(_moto.getLastEvent()).c_str());

    pService->start();

    NimBLEAdvertising* pAdv = NimBLEDevice::getAdvertising();
    pAdv->addServiceUUID(BLE_SERVICE_UUID);
    pAdv->setName(BLE_DEVICE_NAME);
    pAdv->enableScanResponse(true);
    pAdv->start();

    Serial.printf("[BLE] Advertising as '%s'\n", BLE_DEVICE_NAME);
}

void MotoBleService::onConnect(NimBLEServer* pServer, NimBLEConnInfo& connInfo) {
    (void)pServer;
    _connected = true;
    _connHandle = connInfo.getConnHandle();
    _disconnectAtMs = 0;
    _sessionAuthenticated = false;
    _manualLockHold = false;
    _farSinceMs = 0;
    resetRssiFilter();

    _sec.rotateNonce();
    pushChallenge(false);
    Serial.printf("[BLE] Client connected, handle=%u\n", _connHandle);
}

void MotoBleService::onDisconnect(NimBLEServer* pServer, NimBLEConnInfo& connInfo, int reason) {
    (void)pServer;
    (void)connInfo;
    _connected = false;
    _connHandle = BLE_HS_CONN_HANDLE_NONE;
    _sessionAuthenticated = false;
    _manualLockHold = false;
    _disconnectAtMs = millis();
    _avgRssi = -127;
    resetRssiFilter();
    Serial.printf("[BLE] Client disconnected, reason=%d\n", reason);
}

void MotoBleService::onWrite(NimBLECharacteristic* pCharacteristic, NimBLEConnInfo& connInfo) {
    (void)connInfo;
    if (pCharacteristic != _pCommandChar || !_cmdQueue) {
        return;
    }

    NimBLEAttValue val = pCharacteristic->getValue();
    size_t len = val.size();
    if (len == 0 || len > MAX_CMD_PACKET_LEN) {
        return;
    }

    CmdPacket pkt{};
    pkt.len = len;
    memcpy(pkt.data, val.data(), len);
    xQueueSend(_cmdQueue, &pkt, 0);
}

void MotoBleService::pushChallenge(bool notifyClient) {
    _pChallengeChar->setValue(_sec.getNonce(), NONCE_LEN);
    if (notifyClient && _connected) {
        _pChallengeChar->notify();
    }
}

void MotoBleService::resetRssiFilter() {
    _rssiCount = 0;
    _rssiIdx = 0;
    memset(_rssiWindow, 0, sizeof(_rssiWindow));
}

String MotoBleService::buildStatusJson(const char* evtName) const {
    char buf[192];
    const char* evt = evtName ? evtName : _moto.getLastEvent();
    snprintf(
        buf, sizeof(buf),
        "{\"locked\":%d,\"ign\":%d,\"eng\":%d,\"prox\":%d,\"rssi\":%d,\"urssi\":%d,\"lrssi\":%d,\"vbat\":%.2f,\"auth\":%d,\"evt\":\"%s\"}",
        _moto.isUnlocked() ? 0 : 1,
        _moto.isIgnitionOn() ? 1 : 0,
        _moto.isEngineRunning() ? 1 : 0,
        _proxEnabled ? 1 : 0,
        static_cast<int>(_avgRssi),
        static_cast<int>(_proxUnlockRssi),
        static_cast<int>(_proxLockRssi),
        _moto.getBatteryVoltage(),
        _sessionAuthenticated ? 1 : 0,
        evt
    );
    return String(buf);
}

void MotoBleService::notifyStatusNow(const char* overrideEvt) {
    if (!_pStatusChar) return;
    String json = buildStatusJson(overrideEvt);
    _pStatusChar->setValue(json.c_str());
    if (_connected) {
        _pStatusChar->notify();
    }
}

void MotoBleService::handleCommandPacket(const CmdPacket& pkt) {
    // Wire format: [hmac(32)] [cmd(1)] [optional payload...]
    if (pkt.len < HMAC_LEN + 1) {
        notifyStatusNow("BAD_PACKET");
        return;
    }

    const uint8_t* providedHmac = pkt.data;
    const uint8_t* signedMsg = pkt.data + HMAC_LEN;
    size_t signedLen = pkt.len - HMAC_LEN;

    AuthResult res = _sec.verifyCommand(signedMsg, signedLen, providedHmac);
    // Always push fresh rotated nonce to client
    pushChallenge(true);

    if (res == AuthResult::LOCKED_OUT) {
        _moto.beep(3, 120, 60);
        notifyStatusNow("AUTH_LOCKOUT");
        return;
    }
    if (res != AuthResult::OK) {
        _moto.beep(2, 120, 60);
        notifyStatusNow("AUTH_FAIL");
        return;
    }

    _sessionAuthenticated = true;
    BleCmd cmd = static_cast<BleCmd>(signedMsg[0]);
    const uint8_t* extra = signedMsg + 1;
    size_t extraLen = signedLen - 1;

    switch (cmd) {
        case BleCmd::UNLOCK:
            _manualLockHold = false;
            _moto.unlock("BLE_UNLOCK");
            notifyStatusNow("BLE_UNLOCK");
            break;

        case BleCmd::LOCK:
            _manualLockHold = true;
            if (_moto.lock(false, "BLE_LOCK")) {
                notifyStatusNow("BLE_LOCK");
            } else {
                notifyStatusNow(_moto.getLastEvent());
            }
            break;

        case BleCmd::START:
            _moto.triggerStarter();
            notifyStatusNow(_moto.getLastEvent());
            break;

        case BleCmd::FIND_BIKE:
            _moto.triggerFindBike();
            notifyStatusNow("FIND_BIKE");
            break;

        case BleCmd::AUTH_PING:
            notifyStatusNow("AUTH_OK");
            break;

        case BleCmd::SET_PROX: {
            if (extraLen != 3) {
                notifyStatusNow("BAD_PROX_CFG");
                break;
            }
            bool enabled = (extra[0] != 0);
            int8_t unl = static_cast<int8_t>(extra[1]);
            int8_t lck = static_cast<int8_t>(extra[2]);
            // Ensure sensible hysteresis (unlock threshold stronger than lock threshold by >= 6 dBm)
            if (unl > -20 || unl < -95 || lck > -30 || lck < -105 || (unl - lck) < 6) {
                notifyStatusNow("BAD_PROX_RANGE");
                break;
            }
            _proxEnabled = enabled;
            _proxUnlockRssi = unl;
            _proxLockRssi = lck;
            _sec.saveProximityConfig(enabled, unl, lck);
            _manualLockHold = false;
            _farSinceMs = 0;
            notifyStatusNow(enabled ? "PROX_ON" : "PROX_OFF");
            break;
        }

        case BleCmd::CHANGE_PIN: {
            if (_sec.setPin(reinterpret_cast<const char*>(extra), extraLen)) {
                _moto.beep(3, 50, 50);
                notifyStatusNow("PIN_CHANGED");
            } else {
                notifyStatusNow("PIN_INVALID");
            }
            break;
        }

        default:
            notifyStatusNow("UNKNOWN_CMD");
            break;
    }
}

void MotoBleService::processPendingCommands() {
    if (!_cmdQueue) return;
    CmdPacket pkt{};
    while (xQueueReceive(_cmdQueue, &pkt, 0) == pdTRUE) {
        handleCommandPacket(pkt);
    }
}

void MotoBleService::updateProximity() {
    uint32_t now = millis();

    // Auto-lock on BLE disconnect after grace period (only if engine is not running)
    if (!_connected) {
        if (_proxEnabled && _moto.isUnlocked() && _disconnectAtMs != 0 &&
            (now - _disconnectAtMs >= PROX_DISCONNECT_GRACE_MS)) {
            _disconnectAtMs = 0;
            _moto.lock(true, "BLE_LOST_LOCK");
        }
        return;
    }

    if (now - _lastRssiSampleMs < PROX_RSSI_INTERVAL_MS) {
        return;
    }
    _lastRssiSampleMs = now;

    int8_t rssi = -127;
    if (_connHandle != BLE_HS_CONN_HANDLE_NONE && ble_gap_conn_rssi(_connHandle, &rssi) == 0) {
        _rssiWindow[_rssiIdx] = rssi;
        _rssiIdx = (_rssiIdx + 1) % PROX_RSSI_WINDOW;
        if (_rssiCount < PROX_RSSI_WINDOW) {
            _rssiCount++;
        }

        int32_t sum = 0;
        for (uint8_t i = 0; i < _rssiCount; ++i) {
            sum += _rssiWindow[i];
        }
        _avgRssi = static_cast<int8_t>(sum / _rssiCount);
    }

    if (!_proxEnabled || !_sessionAuthenticated || _rssiCount < PROX_RSSI_WINDOW) {
        return;
    }

    if (_avgRssi <= _proxLockRssi) {
        // User walked far enough -> clear manual lock hold
        _manualLockHold = false;
        if (_moto.isUnlocked()) {
            if (_farSinceMs == 0) {
                _farSinceMs = now;
            } else if (now - _farSinceMs >= PROX_FAR_HOLD_MS) {
                _farSinceMs = 0;
                _moto.lock(true, "PROX_LOCK");
            }
        }
    } else {
        _farSinceMs = 0;
        if (_avgRssi >= _proxUnlockRssi && !_moto.isUnlocked() && !_manualLockHold) {
            _moto.unlock("PROX_UNLOCK");
        }
    }
}

void MotoBleService::update() {
    processPendingCommands();
    updateProximity();

    uint32_t now = millis();
    if (_connected && (now - _lastStatusNotifyMs >= 1500)) {
        _lastStatusNotifyMs = now;
        notifyStatusNow();
    }
}
