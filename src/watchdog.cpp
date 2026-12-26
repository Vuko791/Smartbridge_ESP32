#include "watchdog.h"
#include "network.h"
#include "modbus_master.h"
#include <esp_task_wdt.h>
#include <LittleFS.h>
#include <vector>

#define WDT_TIMEOUT_SEC 120
#define RESTART_LOG_FILE "/restarts.txt"
extern uint8_t lastLoopStep;

WatchdogConfig wdtConfig;

static uint32_t wdtStartTime = 0;
static bool sdongleReconnectTried = false;

void loadDefaultWatchdogConfig() {
  wdtConfig.enabled = true;
  wdtConfig.emailEnabled = false;
  wdtConfig.smtpServer     = "https://gmail.com";
  wdtConfig.smtpPort = 465;
  wdtConfig.emailUser = "";
  wdtConfig.emailPass = "";
  wdtConfig.emailRecipient = "";
}

static void logBootReason() {
  esp_reset_reason_t reason = esp_reset_reason();
  String reasonText = "Uruchomienie / Zasilanie (kod: " + String((int)reason) + ")";
  if (reason == ESP_RST_BROWNOUT) {
    reasonText = "Spadek napiecia zasilania (Brownout)";
  } else if (reason == ESP_RST_INT_WDT) {
    reasonText = "Watchdog przerwan (Interrupt WDT)";
  } else if (reason == ESP_RST_TASK_WDT || reason == ESP_RST_WDT) {
    reasonText = "Watchdog sprzetowy (zawieszenie petli, krok: " + String(lastLoopStep) + ")";
  } else if (reason == ESP_RST_PANIC) {
    reasonText = "Blad krytyczny (Panic)";
  } else if (reason == ESP_RST_SW) {
    return;
  }

  File f = LittleFS.open(RESTART_LOG_FILE, FILE_APPEND);
  if (f) {
    f.printf("%lu|%s|%s\n", (unsigned long)time(nullptr), getFormattedTime().c_str(), reasonText.c_str());
    f.close();
  }
}

void initWatchdog() {
  // loadDefaultWatchdogConfig();
  wdtStartTime = millis();

  if (!LittleFS.begin(true)) {
    Serial.println("[WDT] Blad montowania LittleFS!");
  } else {
    logBootReason();
  }

  esp_task_wdt_init(WDT_TIMEOUT_SEC, true);
  esp_task_wdt_add(NULL);
  Serial.printf("[WDT] Watchdog sprzetowy aktywny (%ds).\n", WDT_TIMEOUT_SEC);
  // Serial.println("[WDT] Watchdog sprzetowy aktywny (45s).");
}

void triggerRestart(const String &reason) {
  Serial.printf("[WDT] Restartowanie ESP32. Powod: %s\n", reason.c_str());

  File f = LittleFS.open(RESTART_LOG_FILE, FILE_APPEND);
  if (f) {
    f.printf("%lu|%s|%s\n", (unsigned long)time(nullptr), getFormattedTime().c_str(), reason.c_str());
    f.close();
  }

  delay(500);
  ESP.restart();
}

void handleWatchdog() {
  esp_task_wdt_reset();

  if (!wdtConfig.enabled) return;

  uint32_t now = millis();
  uint32_t age = (lastGoodPoll != 0) ? (now - lastGoodPoll) : (now - wdtStartTime);

  if (age > 90000 && !sdongleReconnectTried) {
    Serial.println("[WDT] Brak danych z SDongle przez 90s - ponowne laczenie TCP...");
     reconnectSDongle();
    sdongleReconnectTried = true;
  }

  if (lastGoodPoll != 0 && (now - lastGoodPoll) < 10000) {
    sdongleReconnectTried = false;
  }

  if (age > 300000) {
    triggerRestart("Brak komunikacji z SDongle przez 5 minut");
  }
}

String getRestartHistory() {
  if (!LittleFS.exists(RESTART_LOG_FILE)) {
    return "Brak zarejestrowanych restartow.";
  }

  File f = LittleFS.open(RESTART_LOG_FILE, FILE_READ);
  if (!f) return "Blad odczytu pliku historii.";

  time_t now = time(nullptr);
  const time_t thirtyDaysSec = 30UL * 86400UL;
  std::vector<String> validLines;
  String result = "";

  while (f.available()) {
    String line = f.readStringUntil('\n');
    line.trim();
    if (line.length() == 0) continue;

    int sep1 = line.indexOf('|');
    int sep2 = line.indexOf('|', sep1 + 1);
    if (sep1 > 0 && sep2 > sep1) {
      time_t logEpoch = (time_t)line.substring(0, sep1).toInt();
      if (now < 1600000000 || logEpoch < 1600000000 || (now - logEpoch) <= thirtyDaysSec) {
        validLines.push_back(line);
        result += line.substring(sep1 + 1, sep2) + " - " + line.substring(sep2 + 1) + "\n";
      }
    }
  }
  f.close();

  File fw = LittleFS.open(RESTART_LOG_FILE, FILE_WRITE);
  if (fw) {
    for (size_t i = 0; i < validLines.size(); i++) {
      fw.println(validLines.at(i));
    }
    fw.close();
  }

  return (result.length() > 0) ? result : "Brak restartow w ostatnich 30 dniach.";
}

void clearRestartHistory() {
  if (LittleFS.exists(RESTART_LOG_FILE)) {
    LittleFS.remove(RESTART_LOG_FILE);
  }
  Serial.println("[WDT] Wyczyszczono historie restartow.");
}
