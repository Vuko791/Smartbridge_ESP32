#pragma once
#include <Arduino.h>
#include <vector>

#define MAX_BLOCK_SIZE 80

enum DeviceType {
  DEV_NONE = 0,
  DEV_SUN2000_INVERTER,
  DEV_DTSU666_METER,
  DEV_SDONGLE,
  DEV_OPTIMIZER,
  DEV_LUNA2000
};

struct RegBlock {
  uint16_t start;
  uint16_t len;
  uint32_t pollIntervalMs;
  uint16_t data[MAX_BLOCK_SIZE];
};

struct ModbusDevice {
  bool active;
  DeviceType type;
  uint8_t modbusID;
  String name;
  uint8_t optCount;
  uint32_t lastReadTime;
  uint32_t errorCount;
  std::vector<RegBlock> blocks;
};

extern std::vector<ModbusDevice> modbusDevices;

extern uint8_t lastPollID;
extern uint16_t lastPollReg;
extern uint16_t lastPollQty;
extern uint32_t lastGoodPoll;

void initModbusMaster();
void handleModbusMaster();

bool getCachedRegisters(uint8_t unitID, uint16_t reg, uint16_t* out, uint16_t qty);

bool writeSingleRegisterSUN2000(uint8_t unitID, uint16_t reg, uint16_t value);
bool writeU32RegisterSUN2000(uint8_t unitID, uint16_t reg, uint32_t value);
bool writeINT32RegisterSUN2000(uint8_t unitID, uint16_t reg, int32_t value);
bool isSDongleConnected();

void reconnectSDongle();
void assignDeviceBlocks(ModbusDevice &dev);