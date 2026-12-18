#include "config.h"
#include "modbus_master.h"
#include "watchdog.h"
#include "ds18b20.h"
#include <LittleFS.h>
#include <ArduinoJson.h>
#include "secrets.h"


NetworkConfig netConfig;
SystemConfig sysConfig;

void loadDefaultConfig() {
  netConfig.apMode    = false;
  netConfig.useDHCP   = false;
  netConfig.ssid     = SECRET_WIFI_SSID;
  netConfig.password = SECRET_WIFI_PASS;
  netConfig.mdnsName  = "smartbridge";
  netConfig.webPort   = 80;
  netConfig.ntpServer = "pool.ntp.org";

  netConfig.ip      = IPAddress(192, 168, 1, 50);
  netConfig.gateway = IPAddress(192, 168, 1, 1);
  netConfig.subnet  = IPAddress(255, 255, 255, 0);
  netConfig.dns1    = IPAddress(192, 168, 1, 1);
  netConfig.dns2    = IPAddress(8, 8, 8, 8);

  sysConfig.webUser = "admin";
  sysConfig.webPass = "admin";

  sysConfig.sdongleIP     = "192.168.1.130";
  sysConfig.sdonglePort   = 502;
  sysConfig.sdongleID     = 100;
  sysConfig.sdongleActive = true;

  sysConfig.slavePort       = 502;
  sysConfig.slaveMaxClients = 5;
  sysConfig.slaveActive     = true;

  loadDefaultWatchdogConfig();
}

bool saveConfigToFlash() {
  JsonDocument doc;

  doc["apMode"]    = netConfig.apMode;
  doc["useDHCP"]   = netConfig.useDHCP;
  doc["ssid"]      = netConfig.ssid;
  doc["password"]  = netConfig.password;
  doc["mdnsName"]  = netConfig.mdnsName;
  doc["webPort"]   = netConfig.webPort;
  doc["ntpServer"] = netConfig.ntpServer;

  JsonArray ipArr = doc["ip"].to<JsonArray>();
  JsonArray gwArr = doc["gw"].to<JsonArray>();
  JsonArray snArr = doc["sn"].to<JsonArray>();
  JsonArray d1Arr = doc["dns1"].to<JsonArray>();
  JsonArray d2Arr = doc["dns2"].to<JsonArray>();

  for (int i = 0; i < 4; i++) {
    ipArr.add(netConfig.ip[i]);
    gwArr.add(netConfig.gateway[i]);
    snArr.add(netConfig.subnet[i]);
    d1Arr.add(netConfig.dns1[i]);
    d2Arr.add(netConfig.dns2[i]);
  }

  doc["webUser"]         = sysConfig.webUser;
  doc["webPass"]         = sysConfig.webPass;
  doc["sdongleIP"]       = sysConfig.sdongleIP;
  doc["sdonglePort"]     = sysConfig.sdonglePort;
  doc["sdongleID"]       = sysConfig.sdongleID;
  doc["sdongleActive"]   = sysConfig.sdongleActive;
  doc["slavePort"]       = sysConfig.slavePort;
  doc["slaveMaxClients"] = sysConfig.slaveMaxClients;
  doc["slaveActive"]     = sysConfig.slaveActive;

  doc["wdtEnabled"]   = wdtConfig.enabled;
  doc["emailEnabled"] = wdtConfig.emailEnabled;
  doc["smtpServer"]   = wdtConfig.smtpServer;
  doc["smtpPort"]     = wdtConfig.smtpPort;
  doc["emailUser"]    = wdtConfig.emailUser;
  doc["emailPass"]    = wdtConfig.emailPass;
  doc["emailRecip"]   = wdtConfig.emailRecipient;

  JsonArray devs = doc["devices"].to<JsonArray>();
  for (size_t i = 0; i < modbusDevices.size(); i++) {
    JsonObject d = devs.add<JsonObject>();
    d["active"]   = modbusDevices.at(i).active;
    d["type"]     = (int)modbusDevices.at(i).type;
    d["id"]       = modbusDevices.at(i).modbusID;
    d["name"]     = modbusDevices.at(i).name;
    d["optCount"] = modbusDevices.at(i).optCount;
  }

  JsonArray dsArr = doc["ds18b20"].to<JsonArray>();
    for (int i = 0; i < dsSensorCount; i++) {
        JsonObject s = dsArr.add<JsonObject>();
        s["address"] = dsSensors[i].address;
        s["name"] = dsSensors[i].name;
        s["offset"] = dsSensors[i].offset;
    }

  File file = LittleFS.open("/config.json", FILE_WRITE);
  if (!file) {
    Serial.println("[CONFIG] Blad otwarcia /config.json do zapisu!");
    return false;
  }

  serializeJson(doc, file);
  file.close();
  Serial.println("[CONFIG] Zapisano konfiguracje w pamieci Flash.");
  return true;
}

bool loadConfigFromFlash() {
  if (!LittleFS.begin(true)) {
    Serial.println("[CONFIG] Blad montowania LittleFS!");
    return false;
  }

  if (!LittleFS.exists("/config.json")) {
    Serial.println("[CONFIG] Brak pliku /config.json - tworze domyslny.");
    saveConfigToFlash();
    return false;
  }

  File file = LittleFS.open("/config.json", FILE_READ);
  if (!file) return false;

  JsonDocument doc;
  DeserializationError err = deserializeJson(doc, file);
  file.close();

  if (err) {
    Serial.println("[CONFIG] Uszkodzony plik JSON - przywracam domyslne.");
    return false;
  }

  netConfig.apMode    = doc["apMode"] | false;
  netConfig.useDHCP   = doc["useDHCP"] | false;
  netConfig.ssid      = doc["ssid"] | SECRET_WIFI_SSID;
  netConfig.password  = doc["password"] | SECRET_WIFI_PASS;
  netConfig.mdnsName  = doc["mdnsName"] | "smartbridge";
  netConfig.webPort   = doc["webPort"] | 80;
  netConfig.ntpServer = doc["ntpServer"] | "pool.ntp.org";

  for (int i = 0; i < 4; i++) {
    netConfig.ip[i]      = doc["ip"][i] | netConfig.ip[i];
    netConfig.gateway[i] = doc["gw"][i] | netConfig.gateway[i];
    netConfig.subnet[i]  = doc["sn"][i] | netConfig.subnet[i];
    netConfig.dns1[i]    = doc["dns1"][i] | netConfig.dns1[i];
    netConfig.dns2[i]    = doc["dns2"][i] | netConfig.dns2[i];
  }

  sysConfig.webUser         = doc["webUser"] | "admin";
  sysConfig.webPass         = doc["webPass"] | "admin";
  sysConfig.sdongleIP       = doc["sdongleIP"] | "192.168.1.130";
  sysConfig.sdonglePort     = doc["sdonglePort"] | 502;
  sysConfig.sdongleID       = doc["sdongleID"] | 100;
  sysConfig.sdongleActive   = doc["sdongleActive"] | true;
  sysConfig.slavePort       = doc["slavePort"] | 502;
  sysConfig.slaveMaxClients = doc["slaveMaxClients"] | 5;
  sysConfig.slaveActive     = doc["slaveActive"] | true;

  wdtConfig.enabled        = doc["wdtEnabled"] | true;
  wdtConfig.emailEnabled   = doc["emailEnabled"] | false;
  wdtConfig.smtpServer     = doc["smtpServer"] | "smtp.gmail.com";
  wdtConfig.smtpPort       = doc["smtpPort"] | 465;
  wdtConfig.emailUser      = doc["emailUser"] | "";
  wdtConfig.emailPass      = doc["emailPass"] | "";
  wdtConfig.emailRecipient = doc["emailRecip"] | "";

  if (doc["devices"].is<JsonArray>()) {
    JsonArray devs = doc["devices"].as<JsonArray>();
    modbusDevices.clear();
    for (JsonObject d : devs) {
      ModbusDevice dev;
      dev.active   = d["active"] | false;
      dev.type     = (DeviceType)(d["type"] | 0);
      dev.modbusID = d["id"] | 1;
      dev.name = d["name"] | "Urzadzenie";
      dev.optCount = d["optCount"] | 0;
      dev.lastReadTime = 0;
      dev.errorCount   = 0;
      assignDeviceBlocks(dev);
      modbusDevices.push_back(dev);
    }
  }

  Serial.println("[CONFIG] Wczytano konfiguracje z pamieci Flash.");
  return true;
}

void factoryReset() {
  Serial.println("[CONFIG] Przywracanie ustawien fabrycznych...");
  LittleFS.remove("/config.json");
  loadDefaultConfig();
  saveConfigToFlash();
  delay(500);
  ESP.restart();
}

void initResetButton() {
  pinMode(PIN_RESET_BTN, INPUT_PULLUP);
}

void handleResetButton() {
  static uint32_t pressStart = 0;

  if (digitalRead(PIN_RESET_BTN) == LOW) {
    if (pressStart == 0) {
      pressStart = millis();
    }
    uint32_t heldMs = millis() - pressStart;

    if (heldMs > 3000) {
      digitalWrite(PIN_LED_STATUS, (millis() / 100) % 2);
    }
  } else {
    if (pressStart != 0) {
      uint32_t heldMs = millis() - pressStart;
      pressStart = 0;

      if (heldMs >= 10000) {
        factoryReset();
      } else if (heldMs >= 3000) {
        Serial.println("[RESET] Przywracanie trybu AP (3s)...");
        netConfig.apMode = true;
        saveConfigToFlash();
        delay(500);
        ESP.restart();
      }
    }
  }
}

void applySavedDS18B20Config() {
    if (!LittleFS.exists("/config.json")) return;
    File file = LittleFS.open("/config.json", FILE_READ);
    if (!file) return;
    JsonDocument doc;
    if (!deserializeJson(doc, file) && doc["ds18b20"].is<JsonArray>()) {
        JsonArray arr = doc["ds18b20"].as<JsonArray>();
        for (size_t i = 0; i < arr.size(); i++) {
            String addr = arr[i]["address"] | "";
            for (int j = 0; j < dsSensorCount; j++) {
                if (dsSensors[j].address == addr) {
                    dsSensors[j].name = arr[i]["name"] | dsSensors[j].name;
                    dsSensors[j].offset = arr[i]["offset"] | 0.0f;
                }
            }
        }
    }
    file.close();
}