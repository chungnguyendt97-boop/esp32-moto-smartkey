#pragma once

#include <Arduino.h>
#include <NimBLEDevice.h>
#include <freertos/FreeRTOS.h>
#include <freertos/queue.h>
#include "config.h"
#include "security.h"
#include "moto_controller.h"

enum class BleCmd : uint8_t {
    UNLOCK     = 0x01,
    LOCK       = 0x02,
    START      = 0x03,
    FIND_BIKE  = 0x04,
    AUTH_PING  = 0x05,
    SET_PROX   = 0x06,
    CHANGE_PIN = 0x07
};

class MotoBleService : public NimBLEServerCallbacks, public NimBLECharacteristicCallbacks {
public:
    MotoBleService(SecurityManager& sec, MotoController& moto);

    void begin();
    void update();
    void notifyStatusNow(const char* overrideEvt = nullptr);

    // NimBLEServerCallbacks
    void onConnect(NimBLEServer* pServer, NimBLEConnInfo& connInfo) override;
    void onDisconnect(NimBLEServer* pServer, NimBLEConnInfo& connInfo, int reason) override;

    // NimBLECharacteristicCallbacks
    void onWrite(NimBLECharacteristic* pCharacteristic, NimBLEConnInfo& connInfo) override;

private:
    static constexpr size_t MAX_CMD_PACKET_LEN = 64;
    struct CmdPacket {
        uint8_t data[MAX_CMD_PACKET_LEN];
        size_t len;
    };

    SecurityManager& _sec;
    MotoController& _moto;

    NimBLEServer* _pServer = nullptr;
    NimBLECharacteristic* _pChallengeChar = nullptr;
    NimBLECharacteristic* _pCommandChar = nullptr;
    NimBLECharacteristic* _pStatusChar = nullptr;

    QueueHandle_t _cmdQueue = nullptr;

    volatile bool _connected = false;
    volatile uint16_t _connHandle = BLE_HS_CONN_HANDLE_NONE;
    volatile uint32_t _disconnectAtMs = 0;

    bool _sessionAuthenticated = false;
    bool _manualLockHold = false;

    // Proximity state
    bool _proxEnabled = false;
    int8_t _proxUnlockRssi = DEFAULT_PROX_UNLOCK_RSSI;
    int8_t _proxLockRssi = DEFAULT_PROX_LOCK_RSSI;

    int8_t _rssiWindow[PROX_RSSI_WINDOW] = {0};
    uint8_t _rssiCount = 0;
    uint8_t _rssiIdx = 0;
    int8_t _avgRssi = -127;
    uint32_t _lastRssiSampleMs = 0;
    uint32_t _farSinceMs = 0;
    uint32_t _lastStatusNotifyMs = 0;

    void processPendingCommands();
    void handleCommandPacket(const CmdPacket& pkt);
    void updateProximity();
    void resetRssiFilter();
    void pushChallenge(bool notifyClient);
    String buildStatusJson(const char* evtName) const;
};
