#pragma once
#include <Arduino.h>

#define MAX_OPTIMIZERS 50

struct OptimizerData {
  uint8_t  addr;      // Adres fizyczny na magistrali
  uint16_t status;    // 0 = Offline, 1 = Online, 2 = Standby
  uint16_t u_in;      // Napięcie panelu [V * 10]
  uint16_t u_out;     // Napięcie wyjściowe [V * 10]
  uint16_t i_out;     // Prąd wyjściowy [A * 100]
  uint16_t power;     // Moc chwilowa [W]
  int16_t  temp;      // Temperatura [°C * 10]
  uint32_t energy;    // Energia całkowita [Wh]
  char sn[21];       // Numer seryjny (SN)
  uint16_t string_no;// Numer stringu PV
  uint16_t position; // Pozycja w stringu
};

extern OptimizerData optList[MAX_OPTIMIZERS];
extern uint8_t optCountFound;
extern uint32_t lastOptPollTime;
extern uint32_t lastOptInverterTime;

void initOptimizers();
bool pollOptimizersFromInverter(uint8_t invID);
bool getOptimizerVirtualRegisters(uint16_t startReg, uint16_t *outBuf, uint16_t qty);