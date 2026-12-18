#include "network.h"
#include "config.h"
#include <WiFi.h>
#include <ESPmDNS.h>
#include <ArduinoOTA.h>
#include <time.h>

void initNetwork() {
  if (netConfig.apMode) {
    WiFi.mode(WIFI_AP);
    WiFi.softAP("smartbridge", "12345678");
    Serial.print("[WIFI] Uruchomiono AP. IP: ");
    Serial.println(WiFi.softAPIP());
    return;
  }

  WiFi.mode(WIFI_STA);

  if (!netConfig.useDHCP) {
    if (!WiFi.config(netConfig.ip, netConfig.gateway, netConfig.subnet, netConfig.dns1, netConfig.dns2)) {
      Serial.println("[WIFI] Blad konfiguracji statycznego IP!");
    }
  }

  Serial.printf("[WIFI] Laczenie z siecia: %s ", netConfig.ssid.c_str());
  WiFi.begin(netConfig.ssid.c_str(), netConfig.password.c_str());

  int attempts = 0;
  while (WiFi.status() != WL_CONNECTED && attempts < 30) {
    delay(500);
    Serial.print(".");
    digitalWrite(PIN_LED_STATUS, !digitalRead(PIN_LED_STATUS));
    attempts++;
  }
  Serial.println();

  if (WiFi.status() == WL_CONNECTED) {
    digitalWrite(PIN_LED_STATUS, HIGH);
    Serial.print("[WIFI] Polaczono! Adres IP: ");
    Serial.println(WiFi.localIP());

  if (MDNS.begin(netConfig.mdnsName.c_str())) {
      Serial.printf("[mDNS] Dostepny pod adresem: http://%s.local\n", netConfig.mdnsName.c_str());
    }

    configTzTime("CET-1CEST,M3.5.0,M10.5.0/3", netConfig.ntpServer.c_str(), "tempus1.gum.gov.pl", "https://google.com");
    struct tm timeinfo;
    for (int i = 0; i < 25 && !getLocalTime(&timeinfo, 200); i++) { delay(10); }
    Serial.println("[NTP] Synchronizacja czasu zakonczona.");

    ArduinoOTA.setHostname(netConfig.mdnsName.c_str());

    ArduinoOTA.onStart([]() {
      Serial.println("[OTA] Rozpoczeto aktualizacje po WiFi...");
    });
    ArduinoOTA.onEnd([]() {
      Serial.println("\n[OTA] Zakonczono! Restartowanie ESP32...");
    });
    ArduinoOTA.onError([](ota_error_t error) {
      Serial.printf("[OTA] Blad[%u]\n", error);
    });
    ArduinoOTA.begin();
    Serial.println("[OTA] Gotowy do wgrywania kodu po WiFi.");
  } else {
    digitalWrite(PIN_LED_STATUS, LOW);
    Serial.println("[WIFI] Nie udalo sie polaczyc! Uruchamiam awaryjny punkt AP: smartbridge (192.168.4.1)");
    WiFi.mode(WIFI_AP_STA);
    WiFi.softAP("smartbridge", "12345678");
  }
}

void handleNetwork() {
  ArduinoOTA.handle();

  if (netConfig.apMode) return;

  // Delikatny błysk diodą (100 ms) co 5 sekund jako sygnał aktywnego połączenia WiFi
  if (WiFi.status() == WL_CONNECTED) {
    static uint32_t lastBlink = 0;
    uint32_t elapsed = millis() - lastBlink;
    if (elapsed >= 5000) {
      lastBlink = millis();
      digitalWrite(PIN_LED_STATUS, HIGH);
    } else if (elapsed >= 100) {
      digitalWrite(PIN_LED_STATUS, LOW);
    }
  }

  static uint32_t lastCheck = 0;
  if (millis() - lastCheck >= 10000) {
    lastCheck = millis();
    if (WiFi.status() != WL_CONNECTED) {
      Serial.println("[WIFI] Utracono polaczenie. Ponowne laczenie...");
      digitalWrite(PIN_LED_STATUS, LOW);
      WiFi.disconnect();
      WiFi.reconnect();
    }
  }
}

String getFormattedTime() {
  struct tm timeinfo;
  if (!getLocalTime(&timeinfo, 10)) {
    return "Brak synchronizacji NTP";
  }
  char buf[32];
  strftime(buf, sizeof(buf), "%Y-%m-%d %H:%M:%S", &timeinfo);
  return String(buf);
}

int getWiFiRSSI() {
  if (WiFi.status() == WL_CONNECTED) {
    return WiFi.RSSI();
  }
  return 0;
}