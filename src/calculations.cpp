#include "calculations.h"
#include "modbus_master.h"
#include <vector>

#define VIRTUAL_UNIT_ID 200
#define VIRTUAL_START_REG 50000
#define VIRTUAL_REG_COUNT 20

CalculatedData calcData;
static std::vector<uint16_t> virtualRegs(VIRTUAL_REG_COUNT, 0);

static float decodeI16(uint16_t v, float gain) {
  return ((int16_t)v) / gain;
}

static int32_t decodeINT32(uint16_t hi, uint16_t lo) {
  return ((int32_t)hi << 16) | lo;
}

static void writeI32ToVirtual(size_t index, int32_t value) {
  if (index + 1 >= virtualRegs.size()) return;
  virtualRegs.at(index)     = (uint16_t)((value >> 16) & 0xFFFF);
  virtualRegs.at(index + 1) = (uint16_t)(value & 0xFFFF);
}

void initCalculations() {
  memset(&calcData, 0, sizeof(CalculatedData));
  Serial.println("[CALC] Modul obliczen i rejestrow wirtualnych (ID 200, reg 50000+) gotowy.");
}

void handleCalculations() {
  static uint32_t lastCalc = 0;
  // Przeliczaj dane co 1 sekundę
  if (millis() - lastCalc < 1000) return;
  lastCalc = millis();

  uint16_t buf[40];

  // 1. Odczyt i obliczenia dla Falownika 1 (ID 1)
  if (getCachedRegisters(1, 32016, buf, 2)) {
    calcData.id1_voltage_dc = decodeI16(buf[0], 10.0);
    calcData.id1_current_dc = decodeI16(buf[1], 100.0);
    calcData.id1_power_dc   = calcData.id1_voltage_dc * calcData.id1_current_dc;
  }

  if (getCachedRegisters(1, 32080, buf, 2)) {
    calcData.id1_active_power_ac = decodeINT32(buf[0], buf[1]);
  }

  // Licznik DTSU666 podpięty pod ID 1 (rejestr 37113)
  if (getCachedRegisters(1, 37113, buf, 2)) {
    int32_t rawMeter = decodeINT32(buf[0], buf[1]);
    calcData.meter_power_ac = -rawMeter;
  }

  // 2. Odczyt i obliczenia dla Falownika 2 (ID 2)
  if (getCachedRegisters(2, 32016, buf, 2)) {
    calcData.id2_voltage_dc = decodeI16(buf[0], 10.0);
    calcData.id2_current_dc = decodeI16(buf[1], 100.0);
    calcData.id2_power_dc   = calcData.id2_voltage_dc * calcData.id2_current_dc;
  }

  if (getCachedRegisters(2, 32080, buf, 2)) {
    calcData.id2_active_power_ac = decodeINT32(buf[0], buf[1]);
  }

  // 3. Sumy całkowite
  calcData.total_power_dc        = calcData.id1_power_dc + calcData.id2_power_dc;
  calcData.total_active_power_ac = calcData.id1_active_power_ac + calcData.id2_active_power_ac;

  // 4. Zapis przeliczonych wartości do wirtualnych rejestrów Modbus (ID 200, start 50000)
  // 50000 (INT32): Suma mocy DC [W]
  writeI32ToVirtual(0, (int32_t)calcData.total_power_dc);
  // 50002 (INT32): Suma mocy czynnej AC obu falowników [W]
  writeI32ToVirtual(2, calcData.total_active_power_ac);
  // 50004 (INT32): Moc licznika sieciowego (-eksport / +import) [W]
  writeI32ToVirtual(4, calcData.meter_power_ac);
  // 50006 (INT32): Moc DC Falownik 1 [W]
  writeI32ToVirtual(6, (int32_t)calcData.id1_power_dc);
  // 50008 (INT32): Moc DC Falownik 2 [W]
  writeI32ToVirtual(8, (int32_t)calcData.id2_power_dc);
}

bool getVirtualRegisters(uint8_t unitID, uint16_t reg, uint16_t* out, uint16_t qty) {
  if (unitID != VIRTUAL_UNIT_ID) return false;
  if (reg < VIRTUAL_START_REG || (reg + qty) > (VIRTUAL_START_REG + VIRTUAL_REG_COUNT)) {
    return false;
  }

  uint16_t offset = reg - VIRTUAL_START_REG;
  for (uint16_t i = 0; i < qty; i++) {
    out[i] = virtualRegs.at(offset + i);
  }
  return true;
}
