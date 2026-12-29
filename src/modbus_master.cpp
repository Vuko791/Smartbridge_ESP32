#include "modbus_master.h"
#include <WiFi.h>
#include <esp_task_wdt.h>
#include "config.h"
#include "optimizers.h"
#include "modbus_slave.h"
#include "calculations.h"
extern uint8_t lastLoopStep;

// IPAddress sdongleIP(192, 168, 1, 138);
// const uint16_t sdPort = 502;
WiFiClient sdClient;

std::vector<ModbusDevice> modbusDevices;

uint8_t lastPollID = 0;
uint16_t lastPollReg = 0;
uint16_t lastPollQty = 0;
uint32_t lastGoodPoll = 0;

static size_t currentDevIdx = 0;
static size_t currentBlockIdx = 0;
static uint32_t waitUntil = 0;

void assignDeviceBlocks(ModbusDevice &dev) {
  dev.blocks.clear();

  if (dev.type == DEV_SDONGLE) {
    dev.blocks.push_back({37498, 20, 1000, {0}});
  }
  else if (dev.type == DEV_SUN2000_INVERTER) {
    if (dev.modbusID == 1) {
      dev.blocks.push_back({37100, 39, 1000,  {0}});
    }
    dev.blocks.push_back({30000, 36, 1000,  {0}});
    dev.blocks.push_back({30070, 13, 1000,  {0}});
    dev.blocks.push_back({32000, 11, 1000, {0}});
    dev.blocks.push_back({32016, 8,  1000,  {0}});
    dev.blocks.push_back({32064, 25, 1000,  {0}});
    dev.blocks.push_back({32090, 26, 1000,  {0}});

    if (dev.modbusID == 1) {
      dev.blocks.push_back({37100, 39, 1000,  {0}});
      dev.blocks.push_back({40000, 2,  1000, {0}});
      dev.blocks.push_back({40126, 2,  1000,  {0}});
      dev.blocks.push_back({47415, 1,  1000,  {0}});
      dev.blocks.push_back({47416, 2,  1000,  {0}});
    } else {
      dev.blocks.push_back({40000, 2,  1000, {0}});
    }
  }
  else if (dev.type == DEV_LUNA2000) {
    dev.blocks.push_back({37000, 25, 1000, {0}});
    dev.blocks.push_back({37760, 10, 1000, {0}});
  }
  else if (dev.type == DEV_DTSU666_METER) {
    dev.blocks.push_back({37100, 39, 1000, {0}});
  }
}

void initModbusMaster() {
  if (!modbusDevices.empty()) return; // Jeśli wczytano już z /config.json, nie nadpisuj

  ModbusDevice d1 = {true,  DEV_SUN2000_INVERTER, 1,   "FV 6,0 kWp", 0, 0, 0, {}};
  ModbusDevice d2 = {true,  DEV_SUN2000_INVERTER, 2,   "FV 6,2 kWp", 0, 0, 0, {}};
  ModbusDevice d3 = {false, DEV_NONE,             3,   "FV nr.3",           0, 0, 0, {}};
  ModbusDevice d4 = {true, DEV_DTSU666_METER,     1,   "DTSU666-H",    0, 0, 0, {}};
  ModbusDevice d5 = {true,  DEV_SDONGLE,          100, "SDongle",       0, 0, 0, {}};
  ModbusDevice d6 = {true, DEV_OPTIMIZER,         2,   "Optymalizatory",       6, 0, 0, {}};
  ModbusDevice d7 = {false, DEV_LUNA2000,         1,   "Luna2000",     0, 0, 0, {}};

  modbusDevices = {d1, d2, d3, d4, d5, d6, d7};

  for (size_t i = 0; i < modbusDevices.size(); i++) {
    assignDeviceBlocks(modbusDevices.at(i));
  }
}


static void buildRequest(uint8_t* req, uint16_t reg, uint16_t len, uint8_t unitID) {
  lastPollID  = unitID;
  lastPollReg = reg;
  lastPollQty = len;

  req[0]  = 0;
  req[1]  = 1;
  req[2]  = 0;
  req[3]  = 0;
  req[4]  = 0;
  req[5]  = 6;
  req[6]  = unitID;
  req[7]  = 3;
  req[8]  = reg >> 8;
  req[9]  = reg & 0xFF;
  req[10] = len >> 8;
  req[11] = len & 0xFF;
}

static bool readBlock(RegBlock &b, uint8_t unitID) {
  if (!sysConfig.sdongleActive) {
    if (sdClient.connected()) sdClient.stop();
    return false;
  }

  if (!sdClient.connected()) {
    sdClient.stop();
    IPAddress targetIP;
    if (!targetIP.fromString(sysConfig.sdongleIP)) return false;
        lastLoopStep = 41;
        if (!sdClient.connect(targetIP, sysConfig.sdonglePort, 2000)) {
            return false;
        }
    delay(200);
  }

  uint8_t req[12];
  uint8_t resp[260];
  buildRequest(req, b.start, b.len, unitID);

  while (sdClient.available()) sdClient.read();

  for (int attempt = 0; attempt < 2; attempt++) {
    lastLoopStep = 42;
    sdClient.write(req, 12);
    lastLoopStep = 43;
 
    uint32_t t0 = millis();
    int idx = 0;
    while (millis() - t0 < 10500) {
      esp_task_wdt_reset();
      handleModbusSlave();
      int avail = sdClient.available();
      if (avail > 0) {
        while (avail-- > 0 && idx < 260) {
          int bIn = sdClient.read();
          if (bIn >= 0) resp[idx++] = (uint8_t)bIn;
        }
        if (idx >= 9 && idx >= (9 + resp[8])) break;
      } else {
        if (!sdClient.connected()) {
          sdClient.stop();
          return false;
        }
        delay(5);
      }
    }
    if (idx < 9) {
      if (attempt == 1) {
        sdClient.stop();
        return false;
      }
      delay(100);
      continue;
    }

      if (idx >= 9 && resp[7] == 0x83) {
      Serial.printf("[MODBUS] Blad wyjatku Modbus (ID:%u Reg:%u Kod:0x%02X)\n", unitID, b.start, resp[8]);
      return false;
    }

    if (idx < 9) {
      delay(50);
      continue;
    }

    int byteCount = resp[8];
    if (byteCount <= 0 || byteCount > 240) {
      delay(50);
      continue;
    }

    int regs = byteCount / 2;
    if (regs > MAX_BLOCK_SIZE) regs = MAX_BLOCK_SIZE;

    for (int i = 0; i < regs; i++) {
      b.data[i] = ((uint16_t)resp[9 + i * 2] << 8) | ((uint16_t)resp[10 + i * 2]);
    }
    return true;
  }
  return false;
}

void handleModbusMaster() {
  if (WiFi.status() != WL_CONNECTED || modbusDevices.empty()) return;
  lastLoopStep = 40;
  uint32_t now = millis();
  if (now < waitUntil) return;

  ModbusDevice &dev = modbusDevices[currentDevIdx];

    if (dev.active && dev.type == DEV_OPTIMIZER) {
        float invPower = (dev.modbusID == 1) ? calcData.id1_power_dc : calcData.id2_power_dc;
        if (invPower > 0.0f && (lastOptPollTime == 0 || millis() - lastOptPollTime >= 300000)) {
            if (pollOptimizersFromInverter(dev.modbusID)) { dev.lastReadTime = millis(); dev.errorCount = 0; }
            else { dev.errorCount++; }
            waitUntil = millis() + 2000;
        }
    currentBlockIdx = 0;
    currentDevIdx = (currentDevIdx + 1) % modbusDevices.size();
    return;
  }
  
  if (!dev.active || dev.blocks.empty() || dev.type == DEV_DTSU666_METER) {
    currentBlockIdx = 0;
    currentDevIdx = (currentDevIdx + 1) % modbusDevices.size();
    return;
  }

  RegBlock &blk = dev.blocks[currentBlockIdx];

  if (readBlock(blk, dev.modbusID)) {
    lastGoodPoll = millis();
    if (dev.type == DEV_SUN2000_INVERTER && dev.modbusID == 1 && blk.start == 37100) {
      for (auto &m : modbusDevices) {
        if (m.type == DEV_DTSU666_METER && m.active && !m.blocks.empty()) {
          m.blocks[0] = blk; m.lastReadTime = lastGoodPoll; m.errorCount = 0;
        }
      }
    }    
  } else {
    dev.errorCount++;
  }

    int activeDevs = 0;
    for (const auto &d : modbusDevices) { if (d.active) activeDevs++; }
    uint32_t interval = (dev.errorCount > 0) ? 3000 : ((activeDevs == 1 && dev.type == DEV_SDONGLE) ? 15000 : blk.pollIntervalMs);
    waitUntil = millis() + interval;
  currentBlockIdx++;
  if (currentBlockIdx >= dev.blocks.size()) {
    dev.lastReadTime = millis();
    dev.errorCount = 0;
    currentBlockIdx = 0;
    currentDevIdx = (currentDevIdx + 1) % modbusDevices.size();
  }
}

bool getCachedRegisters(uint8_t unitID, uint16_t reg, uint16_t* out, uint16_t qty) {
  if (qty > MAX_BLOCK_SIZE) qty = MAX_BLOCK_SIZE;
  for (int j = 0; j < qty; j++) out[j] = 0;

  bool found = false;
  for (size_t d = 0; d < modbusDevices.size(); d++) {
    if (!modbusDevices[d].active || modbusDevices[d].modbusID != unitID) continue;

    for (size_t i = 0; i < modbusDevices[d].blocks.size(); i++) {
      uint16_t start = modbusDevices[d].blocks[i].start;
      uint16_t end   = start + modbusDevices[d].blocks[i].len;

      if (reg < end && (reg + qty) > start) {
        for (int j = 0; j < qty; j++) {
          uint16_t addr = reg + j;
          if (addr >= start && addr < end) {
            out[j] = modbusDevices[d].blocks[i].data[addr - start];
            found = true;
          }
        }
      }
    }
  }
  return found;
}

bool writeSingleRegisterSUN2000(uint8_t unitID, uint16_t reg, uint16_t value) {
  if (!sdClient.connected()) {
    sdClient.stop();
    IPAddress targetIP;
    if (!targetIP.fromString(sysConfig.sdongleIP)) return false;
    if (!sdClient.connect(targetIP, sysConfig.sdonglePort, 2000)) return false;
    delay(200);
  }

  uint8_t req[12] = {
    0, 2, 0, 0, 0, 6, unitID, 6,
    (uint8_t)(reg >> 8), (uint8_t)(reg & 0xFF),
    (uint8_t)(value >> 8), (uint8_t)(value & 0xFF)
  };
  while (sdClient.available()) sdClient.read();
  sdClient.write(req, 12);

  uint32_t t0 = millis();
  while (millis() - t0 < 3000) {
    yield();
    if (sdClient.available() >= 12) {
      uint8_t resp[12];
      sdClient.read(resp, 12);
      return (resp[7] == 6);
    }
    delay(1);
  }
  return false;
}

bool writeU32RegisterSUN2000(uint8_t unitID, uint16_t reg, uint32_t value) {
  if (!sdClient.connected()) {
    sdClient.stop();
    IPAddress targetIP;
    if (!targetIP.fromString(sysConfig.sdongleIP)) return false;
    if (!sdClient.connect(targetIP, sysConfig.sdonglePort, 2000)) return false;
    delay(200);
  }

  uint16_t hi = (value >> 16) & 0xFFFF;
  uint16_t lo = value & 0xFFFF;
  uint8_t req[17] = {
    0, 3, 0, 0, 0, 11, unitID, 16,
    (uint8_t)(reg >> 8), (uint8_t)(reg & 0xFF), 0, 2, 4,
    (uint8_t)(hi >> 8), (uint8_t)(hi & 0xFF),
    (uint8_t)(lo >> 8), (uint8_t)(lo & 0xFF)
  };

  while (sdClient.available()) sdClient.read();
  sdClient.write(req, 17);

  uint32_t t0 = millis();
  while (millis() - t0 < 3000) {
    yield();
    if (sdClient.available() >= 12) {
      uint8_t resp[12];
      sdClient.read(resp, 12);
      return (resp[7] == 16);
    }
    delay(1);
  }
  return false;
}

bool writeINT32RegisterSUN2000(uint8_t unitID, uint16_t reg, int32_t value) {
  return writeU32RegisterSUN2000(unitID, reg, (uint32_t)value);
}

void reconnectSDongle() {
  sdClient.stop();
  Serial.println("[MODBUS] Wymuszono zamkniecie polaczenia TCP z SDongle.");
}

bool isSDongleConnected() {
  return sdClient.connected();
}