#pragma once
#include <Arduino.h>
#include <IPAddress.h>

// ================= WERSJA I NAZWA =================
#define FIRMWARE_VERSION "1.0.1"
#define DEVICE_NAME      "SmartBridge ESP32-D0WD-V3"
#define SERIAL_NUMBER    "0000001"

// ================= PINY GPIO =================
#define PIN_LED_STATUS   2   // Wbudowana niebieska dioda
#define PIN_RESET_BTN    33  // Przycisk RESET (zwierany do masy GND)
#define PIN_DS18B20 16  // Temperatura

// ================= STRUKTURA KONFIGURACJI SIECI =================
struct NetworkConfig {
  bool apMode;
  bool useDHCP;
  String ssid;
  String password;
  String mdnsName;
  uint16_t webPort;
  IPAddress ip;
  IPAddress gateway;
  IPAddress subnet;
  IPAddress dns1;
  IPAddress dns2;
  String ntpServer;
};

// ================= STRUKTURA ADMINISTRACJI I MODBUS =================
struct SystemConfig {
  String webUser;
  String webPass;

  // Ustawienia połączenia z SDongle
  String sdongleIP;
  uint16_t sdonglePort;
  uint8_t sdongleID;
  bool sdongleActive;

  // Ustawienia serwera Modbus TCP na ESP32
  uint16_t slavePort;
  uint8_t slaveMaxClients;
  bool slaveActive;
};

extern NetworkConfig netConfig;
extern SystemConfig sysConfig;

// Zarządzanie konfiguracją w pamięci Flash (LittleFS)
void loadDefaultConfig();
bool loadConfigFromFlash();
bool saveConfigToFlash();
void factoryReset();

// Obsługa przycisku RESET w pętli głównej loop()
void initResetButton();
void handleResetButton();
