#pragma once
#include <Arduino.h>

// Struktura przechowująca przeliczone dane (do wyświetlania na WWW, w JSON i na rejestrach wirtualnych)
struct CalculatedData {
  // Falownik 1 (ID 1)
  float id1_voltage_dc;
  float id1_current_dc;
  float id1_power_dc;
  int32_t id1_active_power_ac;

  // Falownik 2 (ID 2)
  float id2_voltage_dc;
  float id2_current_dc;
  float id2_power_dc;
  int32_t id2_active_power_ac;

   // Sumy obliczone przez ESP32
  float total_power_dc;
  int32_t total_active_power_ac;
  int32_t meter_power_ac;

  // Dane odczytane bezpośrednio z SDongle (37498-37517 wg dokumentacji Huawei)
  uint32_t sd_total_input_power;   // 37498 (U32) [W]
  uint32_t sd_load_power;          // 37500 (U32) [W]
  int32_t  sd_grid_power;          // 37502 (INT32) [W] (+ kupno, - sprzedaz)
  int32_t  sd_total_battery_power; // 37504 (INT32) [W] (+ ladowanie, - rozladowanie)
  int32_t  sd_total_active_power;  // 37516 (INT32) [W]
};

extern CalculatedData calcData;

// Inicjalizacja modułu obliczeń
void initCalculations();

// Cykliczne przeliczanie danych w pętli loop()
void handleCalculations();

// Odczyt wirtualnych rejestrów Modbus (np. pod ID 200, rejestry od 50000 w górę)
bool getVirtualRegisters(uint8_t unitID, uint16_t reg, uint16_t* out, uint16_t qty);
