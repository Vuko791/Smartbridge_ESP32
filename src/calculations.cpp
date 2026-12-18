#include "calculations.h"
#include "modbus_master.h"
#include "config.h"
#include "optimizers.h"

CalculatedData calcData;

static uint16_t getU16(uint8_t devID, uint16_t reg) {
  for (size_t i = 0; i < modbusDevices.size(); i++) {
    if (modbusDevices.at(i).modbusID == devID) {
      for (size_t b = 0; b < modbusDevices.at(i).blocks.size(); b++) {
        RegBlock &blk = modbusDevices.at(i).blocks.at(b);
        if (reg >= blk.start && reg < blk.start + blk.len) {
          return blk.data[reg - blk.start];
        }
      }
    }
  }
  return 0;
}

static uint32_t getU32(uint8_t devID, uint16_t reg) {
  uint16_t hi = getU16(devID, reg);
  uint16_t lo = getU16(devID, reg + 1);
  return ((uint32_t)hi << 16) | lo;
}

static int32_t getI32(uint8_t devID, uint16_t reg) {
  return (int32_t)getU32(devID, reg);
}

static int16_t getI16(uint8_t devID, uint16_t reg) {
  return (int16_t)getU16(devID, reg);
}

void initCalculations() {
  memset(&calcData, 0, sizeof(calcData));
}

void handleCalculations() {
  // Falownik ID 1: srednie napiecie DC z PV1 i PV2 oraz suma pradow DC
  float u1_pv1 = getU16(1, 32016) / 10.0f;
  float u1_pv2 = getU16(1, 32018) / 10.0f;
  float i1_pv1 = getI16(1, 32017) / 100.0f;
  float i1_pv2 = getI16(1, 32019) / 100.0f;

  calcData.id1_voltage_dc      = (u1_pv1 + u1_pv2) / 2.0f;
  calcData.id1_current_dc      = i1_pv1 + i1_pv2;
  calcData.id1_power_dc        = (float)getI32(1, 32064);
  calcData.id1_active_power_ac = getI32(1, 32080);

  // Falownik ID 2: srednie napiecie DC z PV1 i PV2 oraz suma pradow DC
  float u2_pv1 = getU16(2, 32016) / 10.0f;
  float u2_pv2 = getU16(2, 32018) / 10.0f;
  float i2_pv1 = getI16(2, 32017) / 100.0f;
  float i2_pv2 = getI16(2, 32019) / 100.0f;

  calcData.id2_voltage_dc      = (u2_pv1 + u2_pv2) / 2.0f;
  calcData.id2_current_dc      = i2_pv1 + i2_pv2;
  calcData.id2_power_dc        = (float)getI32(2, 32064);
  calcData.id2_active_power_ac = getI32(2, 32080);

  // Sumy instalacji obliczone przez ESP32
  calcData.total_power_dc        = calcData.id1_power_dc + calcData.id2_power_dc;
  calcData.total_active_power_ac = calcData.id1_active_power_ac + calcData.id2_active_power_ac;
  calcData.meter_power_ac        = getI32(1, 37113);

  // Odczyt z SDongle (ID 100) wg tabeli 18-22
  uint8_t sdId = sysConfig.sdongleID;
  calcData.sd_total_input_power   = getU32(sdId, 37498);
  calcData.sd_load_power          = getU32(sdId, 37500);
  calcData.sd_grid_power          = getI32(sdId, 37502);
  calcData.sd_total_battery_power = getI32(sdId, 37504);
  calcData.sd_total_active_power  = getI32(sdId, 37516);
}
// Udostępnianie wirtualnych rejestrów z obliczeniami dla zewnętrznych klientów Modbus TCP (np. Home Assistant)
bool getVirtualRegisters(uint8_t unitID, uint16_t startReg, uint16_t *outBuf, uint16_t qty) {
  // Wirtualne rejestry udostępniamy np. pod ID 200 (od adresu 45000)
  if (unitID != 200) return false;
  if (getOptimizerVirtualRegisters(startReg, outBuf, qty)) return true;
if (startReg < 45000 || (startReg + qty) > 45010) return false;

  for (uint16_t i = 0; i < qty; i++) {
    uint16_t reg = startReg + i;
    switch (reg) {
      case 45000: outBuf[i] = (uint16_t)(calcData.id1_voltage_dc * 10.0f); break;
      case 45001: outBuf[i] = (uint16_t)(calcData.id1_current_dc * 100.0f); break;
      case 45002: outBuf[i] = (uint16_t)((uint32_t)calcData.id1_power_dc >> 16); break;
      case 45003: outBuf[i] = (uint16_t)((uint32_t)calcData.id1_power_dc & 0xFFFF); break;
      case 45004: outBuf[i] = (uint16_t)((uint32_t)calcData.total_power_dc >> 16); break;
      case 45005: outBuf[i] = (uint16_t)((uint32_t)calcData.total_power_dc & 0xFFFF); break;
      case 45006: outBuf[i] = (uint16_t)((uint32_t)calcData.total_active_power_ac >> 16); break;
      case 45007: outBuf[i] = (uint16_t)((uint32_t)calcData.total_active_power_ac & 0xFFFF); break;
      case 45008: outBuf[i] = (uint16_t)((uint32_t)calcData.meter_power_ac >> 16); break;
      case 45009: outBuf[i] = (uint16_t)((uint32_t)calcData.meter_power_ac & 0xFFFF); break;
      default:    outBuf[i] = 0; break;
    }
  }
  return true;
}
