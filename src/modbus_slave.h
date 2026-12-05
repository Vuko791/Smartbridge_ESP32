#pragma once
#include <Arduino.h>
#include <IPAddress.h>

// Zmienne diagnostyczne ostatniego klienta (do podglądu na stronie WWW)
extern IPAddress lastModbusClientIP;
extern uint8_t lastClientID;
extern uint16_t lastClientReg;
extern uint16_t lastClientQty;

// Uruchomienie serwera Modbus TCP (domyślnie port 502)
void initModbusSlave(uint16_t port = 502);

// Obsługa zapytań od klientów w głównej pętli loop()
void handleModbusSlave();
