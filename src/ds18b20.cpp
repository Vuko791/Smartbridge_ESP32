#include "ds18b20.h"
#include "config.h"
#include "network.h" // dla getFormattedTime()

#include <OneWire.h>
#include <DallasTemperature.h>

OneWire oneWire(PIN_DS18B20);
DallasTemperature sensors(&oneWire);

DsSensorData dsSensors[MAX_DS_SENSORS];
int dsSensorCount = 0;
static uint32_t lastDsPoll = 0;

String addrToString(DeviceAddress deviceAddress) {
    String addr = "0x";
    for (uint8_t i = 0; i < 8; i++) {
        if (deviceAddress[i] < 16) addr += "0";
        addr += String(deviceAddress[i], HEX);
    }
    addr.toUpperCase();
    return addr;
}

void initDS18B20() {
    sensors.begin();
    sensors.setWaitForConversion(false);
    dsSensorCount = sensors.getDeviceCount();
    if (dsSensorCount > MAX_DS_SENSORS) dsSensorCount = MAX_DS_SENSORS;

    DeviceAddress tempAddr;
    for (int i = 0; i < dsSensorCount; i++) {
        if (sensors.getAddress(tempAddr, i)) {
            dsSensors[i].active = true;
            dsSensors[i].address = addrToString(tempAddr);
            dsSensors[i].name = "Czujnik #" + String(i + 1);
            dsSensors[i].offset = 0.0;
            dsSensors[i].temp = 0.0;
            dsSensors[i].lastReadTime = "-";
            dsSensors[i].lastReadMillis = 0;
            dsSensors[i].ok = false;
            dsSensors[i].errors = 0;
        }
    }
    applySavedDS18B20Config();
    if (dsSensorCount > 0) {
        sensors.requestTemperatures();
    }
}

void handleDS18B20() {
    if (dsSensorCount == 0) return;

    static bool firstReadDone = false;
    uint32_t interval = firstReadDone ? 60000 : 10000;

    if (millis() - lastDsPoll >= interval) {
        lastDsPoll = millis();
        firstReadDone = true;

        for (int i = 0; i < dsSensorCount; i++) {
            float t = sensors.getTempCByIndex(i);
      if (t != DEVICE_DISCONNECTED_C && t > -55.0 && t < 125.0 && t != 85.0) {
                dsSensors[i].temp = t + dsSensors[i].offset;
                dsSensors[i].lastReadTime = getFormattedTime();
                dsSensors[i].lastReadMillis = millis();
                dsSensors[i].ok = true;
            } else {
                dsSensors[i].ok = false;
                dsSensors[i].errors++;
            }
        }
        sensors.requestTemperatures();
    }
}