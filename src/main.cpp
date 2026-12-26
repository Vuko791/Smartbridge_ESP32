#include <Arduino.h>
#include "config.h"
#include "network.h"
#include "modbus_master.h"
#include "modbus_slave.h"
#include "watchdog.h"
#include "calculations.h"
#include "web_server.h"
#include "optimizers.h"
#include "ds18b20.h"

uint32_t maxLoopDurationMs = 0;
RTC_NOINIT_ATTR uint8_t lastLoopStep;

void setup() {
  Serial.begin(115200);
  delay(500);

  pinMode(PIN_LED_STATUS, OUTPUT);
  digitalWrite(PIN_LED_STATUS, LOW);
  
  loadDefaultConfig();
  loadConfigFromFlash();
  initNetwork();

  struct tm timeinfo;
  for (int i = 0; i < 25 && !getLocalTime(&timeinfo, 200); i++) {
    delay(10);
  }

  initWatchdog();
  initOptimizers();
  initDS18B20();
  initModbusMaster();
  initModbusSlave(sysConfig.slavePort);
  initCalculations();
  initWebServer();
}


void loop() {
  uint32_t loopStart = millis();
  lastLoopStep = 1; handleResetButton();
  lastLoopStep = 2; handleNetwork();
  lastLoopStep = 3; handleWatchdog();
  lastLoopStep = 4; handleModbusMaster();
  lastLoopStep = 5; handleModbusSlave();
  lastLoopStep = 6; handleCalculations();
  lastLoopStep = 7; handleWebServer();
  lastLoopStep = 8; handleDS18B20();
  lastLoopStep = 0;
  
  uint32_t loopTime = millis() - loopStart;
  if (loopTime > maxLoopDurationMs) {
    maxLoopDurationMs = loopTime;
  }

  static uint32_t lastPrint = 0;
  if (millis() - lastPrint >= 10000) {
    lastPrint = millis();
    uint32_t age = (lastGoodPoll == 0) ? 0 : (millis() - lastGoodPoll) / 1000;
    Serial.printf("[STATUS] Czas: %s | SDongle: %u s temu | Suma DC: %.0f W | Licznik: %d W\n",
                  getFormattedTime().c_str(),
                  age,
                  calcData.total_power_dc,
                  calcData.meter_power_ac);
  }
}