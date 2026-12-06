#include <Arduino.h>
#include "config.h"
#include "security.h"
#include "moto_controller.h"
#include "ble_service.h"

SecurityManager gSecurity;
MotoController  gMoto;
MotoBleService  gBle(gSecurity, gMoto);

void onMotoStateChanged(const char* evt) {
    Serial.printf("[MOTO] Event=%s | Unlocked=%d | Ign=%d | Eng=%d | Vbat=%.2fV\n",
                  evt,
                  gMoto.isUnlocked(),
                  gMoto.isIgnitionOn(),
                  gMoto.isEngineRunning(),
                  gMoto.getBatteryVoltage());
    gBle.notifyStatusNow(evt);
}

void setup() {
    Serial.begin(115200);
    delay(200);
    Serial.println("\n=== ESP32 MOTO SMARTKEY BOOT ===");

    gSecurity.begin();
    gMoto.begin();
    gMoto.setStateChangeCallback(onMotoStateChanged);
    gBle.begin();

    Serial.printf("[SEC] PIN loaded (%s). Default is '%s' on first flash.\n",
                  gSecurity.getPinHint().c_str(), DEFAULT_PIN);
}

void loop() {
    gMoto.update();
    gBle.update();
    delay(10);
}
