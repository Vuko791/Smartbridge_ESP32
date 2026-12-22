#include "web_server.h"
#include "config.h"
#include "network.h"
#include "modbus_master.h"
#include "modbus_slave.h"
#include "watchdog.h"
#include "calculations.h"
#include "optimizers.h"
#include "ds18b20.h"

#include <WebServer.h>
#include <LittleFS.h>
#include <ArduinoJson.h>
#include <WiFi.h>
#include <Update.h>



static WebServer* server = nullptr;
static uint32_t bootEpoch = 0;
static String uploadedConfigData = "";
extern uint32_t maxLoopDurationMs;

// Autoryzacja HTTP Basic Auth (login i hasło z konfiguracji)
static bool checkAuth() {
  if (!server->authenticate(sysConfig.webUser.c_str(), sysConfig.webPass.c_str())) {
    server->requestAuthentication(BASIC_AUTH, "SmartBridge ESP32", "Wymagane logowanie");
    return false;
  }
  return true;
}

// 1. Główna strona WWW ładowana z pamięci LittleFS (/index.html)
static void handleRoot() {
  if (!server->hasArg("kiosk") && !checkAuth()) return;
  if (!LittleFS.exists("/index.html")) {
    server->send(200, "text/html; charset=utf-8",
      "<h2>SmartBridge ESP32 dziala!</h2>"
      "<p>Brak pliku <b>/index.html</b> w pamieci LittleFS. Wgraj obraz systemu plikow (Upload Filesystem Image) w PlatformIO.</p>"
      "<p><a href='/api/all'>Zobacz dane JSON (/api/all)</a> | <a href='/api/status'>Status (/api/status)</a></p>");
    return;
  }

  File file = LittleFS.open("/index.html", "r");
  server->streamFile(file, "text/html");
  file.close();
}

static uint16_t readDevU16(ModbusDevice &dev, uint16_t reg) {
  for (size_t b = 0; b < dev.blocks.size(); b++) {
    RegBlock &blk = dev.blocks.at(b);
    if (reg >= blk.start && reg < blk.start + blk.len) {
      return blk.data[reg - blk.start];
    }
  }
  return 0;
}

static uint32_t readDevU32(ModbusDevice &dev, uint16_t reg) {
  return ((uint32_t)readDevU16(dev, reg) << 16) | readDevU16(dev, reg + 1);
}

static String readDevString(ModbusDevice &dev, uint16_t startReg, uint8_t regCount) {
  String res = "";
  for (uint8_t i = 0; i < regCount; i++) {
    uint16_t val = readDevU16(dev, startReg + i);
    char c1 = (char)(val >> 8);
    char c2 = (char)(val & 0xFF);
    if (c1 >= 32 && c1 <= 126) res += c1;
    if (c2 >= 32 && c2 <= 126) res += c2;
  }
  res.trim();
  return res.length() > 0 ? res : "-";
}


// 2. Zakładka "Dane API" - pełne dane z falowników, obliczeń i rejestrów
static void handleApiAll() {
  JsonDocument doc;

  doc["device"]   = DEVICE_NAME;
  doc["firmware"] = FIRMWARE_VERSION;
  doc["ip"]       = WiFi.localIP().toString();
  doc["time"]     = getFormattedTime();
  doc["uptime_s"] = millis() / 1000;

  // Ustawienia SDongle dla formularza WWW
  doc["sdongle_ip"]     = sysConfig.sdongleIP;
  doc["sdongle_port"]   = sysConfig.sdonglePort;
  doc["sdongle_id"]     = sysConfig.sdongleID;
  doc["slave_port"]     = sysConfig.slavePort;
  doc["slave_clients"]  = sysConfig.slaveMaxClients;
  doc["slave_active"]   = sysConfig.slaveActive;
  doc["net_ap_mode"]    = netConfig.apMode;
  doc["net_mdns"]       = netConfig.mdnsName;
  doc["net_port"]       = netConfig.webPort;
  doc["net_ssid"] = netConfig.ssid;
  doc["net_dhcp"] = netConfig.useDHCP;
  doc["net_ip"] = netConfig.ip.toString();
  doc["net_sn"]         = netConfig.subnet.toString();
  doc["net_gw"]         = netConfig.gateway.toString();
  doc["net_dns1"]       = netConfig.dns1.toString();
  doc["wdt_enabled"]    = wdtConfig.enabled;

  // Przeliczone dane do tabeli na stronie głównej
  JsonObject calc = doc["calculated"].to<JsonObject>();
  calc["id1_u_dc"]     = calcData.id1_voltage_dc;
  calc["id1_i_dc"]     = calcData.id1_current_dc;
  calc["id1_p_dc"]     = calcData.id1_power_dc;
  calc["id1_p_ac"]     = calcData.id1_active_power_ac;
  calc["id2_u_dc"]     = calcData.id2_voltage_dc;
  calc["id2_i_dc"]     = calcData.id2_current_dc;
  calc["id2_p_dc"]     = calcData.id2_power_dc;
  calc["id2_p_ac"]     = calcData.id2_active_power_ac;
  calc["total_p_dc"]   = calcData.total_power_dc;
  calc["total_p_ac"]   = calcData.total_active_power_ac;
  calc["meter_p_ac"]   = calcData.meter_power_ac;
  calc["sd_input_p"]   = calcData.sd_total_input_power;
  calc["sd_load_p"]    = calcData.sd_load_power;
  calc["sd_grid_p"]    = calcData.sd_grid_power;
  calc["sd_batt_p"]    = calcData.sd_total_battery_power;
  calc["sd_active_p"]  = calcData.sd_total_active_power;

  // Lista urządzeń i ich stan + pełne parametry dla falowników
  JsonArray devArr = doc["devices"].to<JsonArray>();
  for (size_t idx = 0; idx < modbusDevices.size(); idx++) {
    ModbusDevice &item = modbusDevices.at(idx);
    JsonObject obj = devArr.add<JsonObject>();
    obj["index"] = idx + 1;
    obj["active"] = item.active;
    obj["type"] = (int)item.type;
    obj["id"] = item.modbusID;
    obj["name"] = item.name;
    obj["optCount"] = item.optCount;
    obj["errors"] = item.errorCount;
    obj["last_age"] = (item.lastReadTime == 0) ? -1 : (int)((millis() - item.lastReadTime) / 1000);

    if ((int)item.type == 1) {
      float v1 = readDevU16(item, 32016) / 10.0f, v2 = readDevU16(item, 32018) / 10.0f;
      float c1 = (int16_t)readDevU16(item, 32017) / 100.0f, c2 = (int16_t)readDevU16(item, 32019) / 100.0f;
      obj["model"] = readDevString(item, 30000, 15);
      obj["u_pv1"] = v1; obj["i_pv1"] = c1; obj["p_dc1"] = v1 * c1;
      obj["u_pv2"] = v2; obj["i_pv2"] = c2; obj["p_dc2"] = v2 * c2;

      obj["p_dc"] = (int32_t)readDevU32(item, 32064); obj["p_ac"] = (int32_t)readDevU32(item, 32080);
      obj["en_gen"] = readDevU32(item, 32106) / 100.0f; obj["en_day"] = readDevU32(item, 32114) / 100.0f;
      obj["v_l1"] = readDevU16(item, 32069) / 10.0f; obj["v_l2"] = readDevU16(item, 32070) / 10.0f; obj["v_l3"] = readDevU16(item, 32071) / 10.0f;
       obj["i_l1"] = (int32_t)readDevU32(item, 32072) / 1000.0f; obj["i_l2"] = (int32_t)readDevU32(item, 32074) / 1000.0f; obj["i_l3"] = (int32_t)readDevU32(item, 32076) / 1000.0f;
      obj["temp"] = (int16_t)readDevU16(item, 32087) / 10.0f; obj["pf"] = (int16_t)readDevU16(item, 32084) / 1000.0f; obj["status_fw"] = readDevU16(item, 32089);
      obj["tm_start"] = readDevU32(item, 32091); obj["tm_stop"] = readDevU32(item, 32093);

    } else if ((int)item.type == 2) {
      obj["mtr_p"] = (int32_t)readDevU32(item, 37113); obj["mtr_q"] = (int32_t)readDevU32(item, 37115); obj["mtr_hz"] = readDevU16(item, 37118) / 100.0f;
      obj["mtr_p1"] = (int32_t)readDevU32(item, 37132); obj["mtr_p2"] = (int32_t)readDevU32(item, 37134); obj["mtr_p3"] = (int32_t)readDevU32(item, 37136);
      obj["mtr_v1"] = readDevU32(item, 37101) / 10.0f; obj["mtr_v2"] = readDevU32(item, 37103) / 10.0f; obj["mtr_v3"] = readDevU32(item, 37105) / 10.0f;
      obj["mtr_i1"] = (int32_t)readDevU32(item, 37107) / 100.0f; obj["mtr_i2"] = (int32_t)readDevU32(item, 37109) / 100.0f; obj["mtr_i3"] = (int32_t)readDevU32(item, 37111) / 100.0f;
      obj["mtr_imp"] = readDevU32(item, 37119) / 100.0f; obj["mtr_exp"] = readDevU32(item, 37121) / 100.0f;

    } else if ((int)item.type == 5) {
      obj["bat_stat"] = readDevU16(item, 37000); obj["bat_soc"] = readDevU16(item, 37760) / 10.0f;
      obj["bat_v"] = readDevU16(item, 37762) / 10.0f; obj["bat_i"] = (int16_t)readDevU16(item, 37763) / 10.0f;
      obj["bat_p"] = (int32_t)readDevU32(item, 37765); obj["bat_t"] = (int16_t)readDevU16(item, 37752) / 10.0f;
      obj["bat_ch_day"] = readDevU32(item, 37784) / 100.0f; obj["bat_dis_day"] = readDevU32(item, 37786) / 100.0f;
    } 
  }

  JsonArray opts = doc["optimizers"].to<JsonArray>();
    doc["opt_age_s"] = (lastOptPollTime == 0) ? -1 : (int)((millis() - lastOptPollTime) / 1000);
    if (lastOptPollTime > 0) {
        time_t pollEpoch = time(nullptr) - ((millis() - lastOptPollTime) / 1000);
        struct tm *ptm = localtime(&pollEpoch);
        char tBuf[16];
        snprintf(tBuf, sizeof(tBuf), "%02d:%02d:%02d", ptm->tm_hour, ptm->tm_min, ptm->tm_sec);
        doc["opt_time"] = String(tBuf);
    } else {
        doc["opt_time"] = "-";
    }
    if (lastOptInverterTime > 86400) {
        time_t invEpoch = (time_t)lastOptInverterTime;
        struct tm *itm = gmtime(&invEpoch);
        char iBuf[16];
        snprintf(iBuf, sizeof(iBuf), "%02d:%02d:%02d", itm->tm_hour, itm->tm_min, itm->tm_sec);
        doc["opt_inv_time"] = String(iBuf);
    } else {
        doc["opt_inv_time"] = "-";
    }
  for (int i = 0; i < optCountFound; i++) {
    JsonObject o = opts.add<JsonObject>();
    o["addr"]   = optList[i].addr;
    o["status"] = optList[i].status;
    o["u_in"]   = optList[i].u_in / 10.0f;
    o["u_out"]  = optList[i].u_out / 10.0f;
    o["i_out"]  = optList[i].i_out / 100.0f;
    o["power"] = optList[i].power / 10.0f;
    o["temp"]   = optList[i].temp / 10.0f;
    o["energy"] = optList[i].energy / 1000.0f;
    o["sn"]        = strlen(optList[i].sn) > 0 ? optList[i].sn : "-";
    o["string_no"] = optList[i].string_no;
    o["position"]  = optList[i].position;
  }

JsonArray dsArr = doc["ds18b20"].to<JsonArray>();
    for (int i = 0; i < dsSensorCount; i++) {
        JsonObject s = dsArr.add<JsonObject>();
        s["address"] = dsSensors[i].address;
        s["name"] = dsSensors[i].name;
        s["offset"] = dsSensors[i].offset;
        s["temp"] = dsSensors[i].temp;
        s["time"] = dsSensors[i].lastReadTime;
        s["ok"] = dsSensors[i].ok;
        s["errors"] = dsSensors[i].errors;
    }

  String out;
  serializeJsonPretty(doc, out);
  server->send(200, "application/json; charset=utf-8", out);
}

// 3. Zakładka "Status" i "INFO" - diagnostyka sieci i sprzętu
static void handleApiStatus() {
  JsonDocument doc;

  doc["product_name"]     = DEVICE_NAME;
  doc["mac_address"]      = WiFi.macAddress();
  doc["dhcp"]             = netConfig.useDHCP ? "Enable" : "Disable";
  doc["ip_lan"]           = WiFi.localIP().toString();
  doc["subnet_mask"]      = WiFi.subnetMask().toString();
  doc["gateway"]          = WiFi.gatewayIP().toString();
  doc["dns"]              = WiFi.dnsIP().toString();
  doc["firmware_version"] = FIRMWARE_VERSION;
  doc["system_time"]      = getFormattedTime();
  doc["uptime_sec"]       = millis() / 1000;
  doc["wifi_state"]       = (WiFi.status() == WL_CONNECTED) ? "Connected" : "Disconnected";
  doc["wifi_rssi"]        = getWiFiRSSI();
  doc["free_heap"]        = ESP.getFreeHeap();
  doc["min_free_heap"]    = ESP.getMinFreeHeap();
  doc["max_alloc_heap"]   = ESP.getMaxAllocHeap();
  doc["loop_max_ms"]      = maxLoopDurationMs;
  doc["last_reset_code"]  = (int)esp_reset_reason();
  doc["serial_number"]    = SERIAL_NUMBER;

  // Diagnostyka Modbus
  doc["last_poll_id"]     = lastPollID;
  doc["last_poll_reg"]    = lastPollReg;
  doc["last_poll_qty"]    = lastPollQty;
  doc["last_client_ip"]   = lastModbusClientIP.toString();
  doc["last_client_id"]   = lastClientID;
  doc["last_client_reg"]  = lastClientReg;
  doc["last_client_qty"]  = lastClientQty;
  doc["restart_history"]  = getRestartHistory();

  // Status połączenia z SDongle
  doc["sdongle_ip"]        = sysConfig.sdongleIP;
  doc["sdongle_port"]      = sysConfig.sdonglePort;
  doc["sdongle_active"]    = sysConfig.sdongleActive ? "ON" : "OFF";
  doc["sdongle_connected"] = isSDongleConnected() ? "Connected" : "Disconnected";
  doc["wdt_enabled"]       = wdtConfig.enabled ? "ON" : "OFF";

  String out;
  serializeJsonPretty(doc, out);
  server->send(200, "application/json; charset=utf-8", out);
}

// 4. Skaner sieci WiFi dla zakładki "Ustawienia sieci LAN"
static void handleWifiScan() {
  if (!checkAuth()) return;

  int n = WiFi.scanNetworks();
  JsonDocument doc;
  JsonArray arr = doc.to<JsonArray>();

  for (int i = 0; i < n; i++) {
    JsonObject net = arr.add<JsonObject>();
    net["ssid"]    = WiFi.SSID(i);
    net["channel"] = WiFi.channel(i);
    net["rssi"]    = WiFi.RSSI(i);
    net["enc"]     = (WiFi.encryptionType(i) == WIFI_AUTH_OPEN) ? "OPEN" : "WPA2 PSK";
  }
  WiFi.scanDelete();

  String out;
  serializeJson(doc, out);
  server->send(200, "application/json", out);
}

// 5. Archiwizacja konfiguracji (pobranie pliku config.json)
static void handleBackup() {
  if (!checkAuth()) return;

  if (!LittleFS.exists("/config.json")) {
    saveConfigToFlash();
  }
  File file = LittleFS.open("/config.json", "r");
  server->sendHeader("Content-Disposition", "attachment; filename=\"smartbridge_backup.json\"");
  server->streamFile(file, "application/json");
  file.close();
}

// Odbieranie pliku konfiguracji wysyłanego z przeglądarki
static void handleRestoreUpload() {
  if (!checkAuth()) return;

  HTTPUpload &upload = server->upload();
  if (upload.status == UPLOAD_FILE_START) {
    uploadedConfigData = "";
  } else if (upload.status == UPLOAD_FILE_WRITE) {
    for (size_t i = 0; i < upload.currentSize; i++) {
      uploadedConfigData += (char)upload.buf[i];
    }
  }
}

// Weryfikacja JSON, zapis do /config.json i restart ESP32
static void handleRestoreComplete() {
  if (!checkAuth()) return;

  if (uploadedConfigData.length() == 0) {
    server->send(400, "text/plain; charset=utf-8", "Blad: Pusty plik konfiguracji!");
    return;
  }

  JsonDocument testDoc;
  DeserializationError err = deserializeJson(testDoc, uploadedConfigData);
  if (err) {
    uploadedConfigData = "";
    server->send(400, "text/plain; charset=utf-8", "Blad: Nieprawidlowy format pliku JSON!");
    return;
  }

  File file = LittleFS.open("/config.json", FILE_WRITE);
  if (!file) {
    uploadedConfigData = "";
    server->send(500, "text/plain; charset=utf-8", "Blad zapisu do pamieci Flash!");
    return;
  }

  file.print(uploadedConfigData);
  file.close();
  uploadedConfigData = "";

  server->send(200, "text/plain; charset=utf-8", "Konfiguracja przywrocona! Restartowanie ESP32...");
  delay(800);
  ESP.restart();
}


// 6. Zapis zmian z formularzy WWW
static void handleSaveSettings() {
  if (!checkAuth()) return;

  if (server->hasArg("plain")) {
    JsonDocument doc;
    if (!deserializeJson(doc, server->arg("plain"))) {
      // Zmiana hasła / loginu
      if (doc["newUser"].is<String>() && doc["newPass"].is<String>()) {
        String oldP = doc["oldPass"] | "";
        if (oldP == sysConfig.webPass) {
          sysConfig.webUser = doc["newUser"].as<String>();
          sysConfig.webPass = doc["newPass"].as<String>();
        } else {
          server->send(403, "text/plain", "Bledne stare haslo");
          return;
        }
      }

      // Zmiana ustawień sieci
      if (doc["ssid"].is<String>()) {
        netConfig.apMode   = doc["apMode"] | false;
        netConfig.useDHCP  = doc["useDHCP"] | false;
        netConfig.ssid     = doc["ssid"].as<String>();
        if (doc["password"].as<String>().length() > 0) {
          netConfig.password = doc["password"].as<String>();
        }
        netConfig.mdnsName = doc["mdnsName"] | netConfig.mdnsName;
        netConfig.webPort  = doc["webPort"] | netConfig.webPort;

        if (doc["ip"].is<String>()) netConfig.ip.fromString(doc["ip"].as<String>());
        if (doc["gw"].is<String>()) netConfig.gateway.fromString(doc["gw"].as<String>());
        if (doc["sn"].is<String>()) netConfig.subnet.fromString(doc["sn"].as<String>());
        if (doc["dns1"].is<String>()) netConfig.dns1.fromString(doc["dns1"].as<String>());
      }

      // Zmiana ustawień SDongle i serwera Slave
      if (doc["sdongleIP"].is<String>()) {
        sysConfig.sdongleIP     = doc["sdongleIP"].as<String>();
        sysConfig.sdonglePort   = doc["sdonglePort"] | 502;
        sysConfig.sdongleID     = doc["sdongleID"] | 100;
         if (doc["sdongleActive"].is<bool>()) {
        sysConfig.sdongleActive = doc["sdongleActive"].as<bool>();
      }

        if (doc["slavePort"].is<int>()) {
          sysConfig.slavePort       = doc["slavePort"] | 502;
          sysConfig.slaveMaxClients = doc["slaveMaxClients"] | 5;
          if (doc["slaveActive"].is<bool>()) {
          sysConfig.slaveActive = doc["slaveActive"].as<bool>();
        }
        }
        reconnectSDongle();
      }

      // Aktualizacja listy 7 urządzeń z zakładki Ustawienia Bridge Modbus
      if (doc["devices"].is<JsonArray>()) {
        JsonArray devs = doc["devices"].as<JsonArray>();
        for (size_t i = 0; i < devs.size() && i < modbusDevices.size(); i++) {
          JsonObject d = devs[i];
          DeviceType newType = (DeviceType)(d["type"] | 0);
          bool typeChanged   = (modbusDevices.at(i).type != newType);

          modbusDevices.at(i).active   = d["active"] | false;
          modbusDevices.at(i).type     = newType;
          modbusDevices.at(i).modbusID = d["id"] | 1;
          modbusDevices.at(i).name     = d["name"] | "Urzadzenie";
          modbusDevices.at(i).optCount = d["optCount"] | 0;

          if (typeChanged) {
            assignDeviceBlocks(modbusDevices.at(i));
          }
        }
      }

      // Zmiana ustawień Watchdoga
      if (doc["wdtEnabled"].is<bool>()) {
        wdtConfig.enabled = doc["wdtEnabled"].as<bool>();
      }

        // Zapis nazw i korekt czujników DS18B20
        if (doc["ds18b20"].is<JsonArray>()) {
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
      
      saveConfigToFlash();
      server->send(200, "text/plain", "Zapisano pomyslnie");
      return;
    }
  }
  server->send(400, "text/plain", "Nieprawidlowe dane JSON");
}


// 7. Aktualizacja OTA przez przeglądarkę (wgrywanie pliku firmware.bin)
static void handleOtaUpload() {
  if (!checkAuth()) return;

  HTTPUpload &upload = server->upload();
  if (upload.status == UPLOAD_FILE_START) {
    Serial.printf("[WEB OTA] Rozpoczeto wgrywanie: %s\n", upload.filename.c_str());
    if (!Update.begin(UPDATE_SIZE_UNKNOWN)) {
      Update.printError(Serial);
    }
  } else if (upload.status == UPLOAD_FILE_WRITE) {
    if (Update.write(upload.buf, upload.currentSize) != upload.currentSize) {
      Update.printError(Serial);
    }
  } else if (upload.status == UPLOAD_FILE_END) {
    if (Update.end(true)) {
      Serial.printf("[WEB OTA] Sukces! Wgrano %u bajtow. Restart...\n", upload.totalSize);
    } else {
      Update.printError(Serial);
    }
  }
}

static File fsFile;
static void handleWebFileUpload() {
  if (!checkAuth()) return;
  HTTPUpload &up = server->upload();
  if (up.status == UPLOAD_FILE_START) fsFile = LittleFS.open("/" + up.filename, FILE_WRITE);
  else if (up.status == UPLOAD_FILE_WRITE && fsFile) fsFile.write(up.buf, up.currentSize);
  else if (up.status == UPLOAD_FILE_END && fsFile) fsFile.close();
}

void initWebServer() {
  if (server != nullptr) {
    delete server;
  }
  server = new WebServer(netConfig.webPort);

  server->on("/", HTTP_GET, handleRoot);
  server->on("/api/all", HTTP_GET, handleApiAll);
  server->on("/api/status", HTTP_GET, handleApiStatus);
  server->on("/api/wifi_scan", HTTP_GET, handleWifiScan);
  server->on("/api/backup", HTTP_GET, handleBackup);
  server->on("/api/restore", HTTP_POST, handleRestoreComplete, handleRestoreUpload);
  server->on("/api/save", HTTP_POST, handleSaveSettings);
  server->on("/app.js", HTTP_GET, []() {
    if (!LittleFS.exists("/app.js")) {
      server->send(404, "text/plain", "Brak /app.js");
      return;
    }
    File file = LittleFS.open("/app.js", "r");
    server->streamFile(file, "application/javascript");
    file.close();
  });
  
  // Akcje systemowe (Restart, Reset fabryczny, Czyszczenie logów Watchdoga, Wylogowanie)
  server->on("/api/restart", HTTP_POST, []() {
    if (!checkAuth()) return;
    server->send(200, "text/plain", "Restartowanie...");
    triggerRestart("Restart reczny ze strony WWW");
  });

  server->on("/api/factory_reset", HTTP_POST, []() {
    if (!checkAuth()) return;
    server->send(200, "text/plain", "Przywracanie ustawien fabrycznych...");
    factoryReset();
  });

  server->on("/api/clear_restarts", HTTP_POST, []() {
    if (!checkAuth()) return;
    clearRestartHistory();
    server->send(200, "text/plain", "Historia wyczyszczona");
  });

  server->on("/logout", HTTP_GET, []() {
    server->send(401, "text/html", "Wylogowano. <a href='/'>Zaloguj ponownie</a>");
  });

  // Aktualizacja OTA przez przeglądarkę
  server->on("/update", HTTP_POST, []() {
    if (!checkAuth()) return;
    server->send(200, "text/plain", Update.hasError() ? "BLAD AKTUALIZACJI" : "OK - RESTART");
    delay(500);
    ESP.restart();
  }, handleOtaUpload);

  server->on("/upload_www", HTTP_POST, []() {
    if (!checkAuth()) return;
    server->sendHeader("Refresh", "3; url=/");
    server->send(200, "text/html; charset=utf-8", "<h3>Pliki WWW wgrane! Powrot za 3 sekundy...</h3>");
  }, handleWebFileUpload);

  server->begin();
  Serial.printf("[WEB] Serwer HTTP uruchomiony na porcie %u\n", netConfig.webPort);
}

void handleWebServer() {
  if (server != nullptr) {
    server->handleClient();
  }
}
