#include "optimizers.h"
#include <WiFi.h>

extern WiFiClient sdClient; // Używamy głównego gniazda TCP z modbus_master.cpp

OptimizerData optList[MAX_OPTIMIZERS];
uint8_t optCountFound = 0;
uint32_t lastOptPollTime = 0;

void initOptimizers() {
    memset(optList, 0, sizeof(optList));
  optCountFound = 0;
}

static uint16_t optTransId = 10;

static int sendFileReq(uint8_t unitID, uint8_t subFunc, uint8_t fileID, uint16_t frameNo, uint8_t *buf) {
  optTransId++;
  uint8_t req[13] = {
    (uint8_t)(optTransId >> 8), (uint8_t)(optTransId & 0xFF), 0, 0, 0,
    (uint8_t)(subFunc == 0x05 ? 7 : 9), unitID, 0x41, subFunc,
    (uint8_t)(subFunc == 0x05 ? 1 : 3), fileID,
    (uint8_t)(frameNo >> 8), (uint8_t)(frameNo & 0xFF)
  };
  int reqLen = (subFunc == 0x05) ? 11 : 13;
  while (sdClient.available()) sdClient.read();
  sdClient.write(req, reqLen);
  uint32_t t0 = millis();
  int idx = 0;
  while (millis() - t0 < 8000) {
    yield();
    while (sdClient.available() && idx < 260) buf[idx++] = sdClient.read();
    if (idx >= 9 && idx >= (6 + ((buf[4] << 8) | buf[5]))) return idx;
    delay(2);
  }
  return -1;
}

// Wysyłanie żądania pliku 0x41 i odbiór paczek binarnych
bool pollOptimizersFromInverter(uint8_t invID) {
  if (!sdClient.connected()) {
    Serial.println("[OPT] Blad: Brak polaczenia TCP z SDongle");
    return false;
  }
  uint8_t rx[260], rawFile[1200];
  delay(1500);

  uint8_t fileID = 0x44;
  int len = sendFileReq(invID, 0x05, fileID, 0, rx);
  if (len < 16 || rx[7] != 0x41) {
    delay(2000);
    fileID = 0x45;
    len = sendFileReq(invID, 0x05, fileID, 0, rx);
  }
  if (len < 16 || rx[7] != 0x41) {
    Serial.printf("[OPT] Blad StartFile ID:%u len:%d hex7:0x%02X hex8:0x%02X\n", invID, len, len > 7 ? rx[7] : 0, len > 8 ? rx[8] : 0);
    return false;
  }

  uint8_t dataFileID = fileID; // Używamy tego samego ID (0x45), które otworzyło sesję w StartFile
  Serial.printf("[OPT] StartOK(0x%02X) len:%d hex:", dataFileID, len);
  for (int i = 0; i < len && i < 20; i++) Serial.printf(" %02X", rx[i]);
  Serial.println();
  delay(1000);

  uint32_t totalBytes = ((uint32_t)rx[15] << 8) | rx[14]; // Rozmiar w Little-Endian (0x00F6 = 246 B)
  if (totalBytes == 0 || totalBytes > sizeof(rawFile)) totalBytes = 600;

  uint32_t copied = 0;
  uint16_t frame = 0;
  while (copied < totalBytes) {
    len = sendFileReq(invID, 0x06, dataFileID, frame++, rx);
    if (frame == 1) {
      Serial.printf("[OPT] Frame0 (file 0x%02X) len:%d hex:", dataFileID, len);
      for (int i = 0; i < len && i < 25; i++) Serial.printf(" %02X", rx[i]);
      Serial.println();
    }
    if (len <= 14 || rx[7] != 0x41) break;

    int chunk = len - 14;
    if (copied + chunk > sizeof(rawFile)) chunk = sizeof(rawFile) - copied;
    memcpy(&rawFile[copied], &rx[14], chunk);
    copied += chunk;
    if (chunk < 200) break;
    delay(200);
  }
  Serial.printf("[OPT] Pobrano bajtow: %u (ramek: %u)\n", copied, frame);
  if (copied < 26) {
    Serial.printf("[OPT] Blad: Za malo danych w pliku (%u bajtow)\n", copied);
    return false;
  }

  Serial.print("[OPT] RAW 30B:");
  for (uint32_t i = 0; i < copied && i < 30; i++) Serial.printf(" %02X", rawFile[i]);
  Serial.println();

  int count = (copied - 6) / 20;
  if (count > MAX_OPTIMIZERS) count = MAX_OPTIMIZERS;
  for (int i = 0; i < count; i++) {
    uint8_t *p = &rawFile[6 + i * 20];
    optList[i].addr   = p[1];
    optList[i].status = ((uint16_t)p[2] << 8) | p[3];
    optList[i].u_in   = ((uint16_t)p[4] << 8) | p[5];
    optList[i].u_out  = ((uint16_t)p[6] << 8) | p[7];
    optList[i].i_out  = ((uint16_t)p[8] << 8) | p[9];
    optList[i].power  = ((uint16_t)p[10] << 8) | p[11];
    optList[i].temp   = (int16_t)(((uint16_t)p[12] << 8) | p[13]);
    optList[i].energy = ((uint32_t)p[14] << 24) | ((uint32_t)p[15] << 16) | ((uint32_t)p[16] << 8) | p[17];
  }
  optCountFound = count;
  lastOptPollTime = millis();
  return true;
}

// Wystawienie zdekodowanych danych pod wymyślonymi rejestrami (50000+ na Unit ID 200)
bool getOptimizerVirtualRegisters(uint16_t startReg, uint16_t *outBuf, uint16_t qty) {
  if (startReg < 50000 || startReg >= 50600) return false;
  for (uint16_t i = 0; i < qty; i++) {
    uint16_t reg = startReg + i;
    if (reg == 50000) { outBuf[i] = optCountFound; continue; } // Rejestr 50000 = liczba wykrytych optymalizatorów
    int optIdx = (reg - 50010) / 10;
    int offset = (reg - 50010) % 10;
    if (optIdx < 0 || optIdx >= MAX_OPTIMIZERS) { outBuf[i] = 0; continue; }
    switch (offset) {
      case 0: outBuf[i] = optList[optIdx].status; break;         // +0: Status (1=Online)
      case 1: outBuf[i] = optList[optIdx].u_in; break;           // +1: U_in [V * 10]
      case 2: outBuf[i] = optList[optIdx].u_out; break;          // +2: U_out [V * 10]
      case 3: outBuf[i] = optList[optIdx].i_out; break;          // +3: I_out [A * 100]
      case 4: outBuf[i] = optList[optIdx].power; break;          // +4: Moc [W]
      case 5: outBuf[i] = (uint16_t)optList[optIdx].temp; break; // +5: Temp [°C * 10]
      case 6: outBuf[i] = optList[optIdx].energy >> 16; break;   // +6: Energia HI [Wh]
      case 7: outBuf[i] = optList[optIdx].energy & 0xFFFF; break;// +7: Energia LO [Wh]
      default: outBuf[i] = 0; break;
    }
  }
  return true;
}