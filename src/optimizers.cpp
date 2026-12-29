#include "optimizers.h"
#include <WiFi.h>
#include <esp_task_wdt.h>
#include "modbus_slave.h"

extern WiFiClient sdClient; // Używamy głównego gniazda TCP z modbus_master.cpp
extern uint8_t lastLoopStep;

OptimizerData optList[MAX_OPTIMIZERS];
uint8_t optCountFound = 0;
uint32_t lastOptPollTime = 0;
uint32_t lastOptInverterTime = 0;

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
  lastLoopStep = 44;
  sdClient.write(req, reqLen);
  lastLoopStep = 45;
  uint32_t t0 = millis();
  int idx = 0;
    while (millis() - t0 < 5000) {
        esp_task_wdt_reset();
        yield();
        handleModbusSlave();
        while (sdClient.available() && idx < 260) buf[idx++] = sdClient.read();
        if (idx >= 9 && idx >= (6 + ((buf[4] << 8) | buf[5]))) return idx;
        delay(2);
  }
  return -1;
}

static int readInvFile(uint8_t unitID, uint8_t fId, uint8_t *dst, size_t maxLen) {
  lastLoopStep = 46;
  uint8_t rx[260];
  int len = sendFileReq(unitID, 0x05, fId, 0, rx);
  if (len < 17 || rx[7] != 0x41) return -1;
  uint32_t total = ((uint32_t)rx[16] << 8) | rx[15], got = 0;
  for (uint16_t frm = 0; got < total && (len = sendFileReq(unitID, 0x06, fId, frm++, rx)) > 25; ) {
    esp_task_wdt_reset();
    int n = min((int)(len - 13), (int)(maxLen - got));
    memcpy(&dst[got], &rx[13], n); got += n; if (n < 200) break;
  }
  return got;
}


// Wysyłanie żądania pliku 0x41 i odbiór paczek binarnych
bool pollOptimizersFromInverter(uint8_t invID) {
  if (!sdClient.connected()) {
    Serial.println("[OPT] Blad: Brak polaczenia TCP z SDongle");
    return false;
  }
  uint8_t rx[260], rawFile[1200];
  delay(1500);

    uint8_t dataFileID = 0x44;
    int len = -1;
    for (int attempt = 1; attempt <= 3; attempt++) {
        len = sendFileReq(invID, 0x05, dataFileID, 0, rx);
        if (len >= 17 && rx[7] == 0x41) break;
        Serial.printf("[OPT] Proba %d/3 nieudana (len:%d), ponawiam...\n", attempt, len);
        delay(1500);
    }

    if (len < 17 || rx[7] != 0x41) {
        Serial.printf("[OPT] Blad StartFile ID:%u len:%d hex7:0x%02X hex8:0x%02X\n", invID, len, len > 7 ? rx[7] : 0, len > 8 ? rx[8] : 0);
        return false;
    }

    Serial.printf("[OPT] StartOK(0x%02X) len:%d hex:", dataFileID, len);
    for (int i = 0; i < len && i < 20; i++) Serial.printf(" %02X", rx[i]);
    Serial.println();

    delay(300);

    uint32_t totalBytes = ((uint32_t)rx[16] << 8) | rx[15];
    if (totalBytes == 0 || totalBytes > sizeof(rawFile)) totalBytes = 600;

  uint32_t copied = 0;
  uint16_t frame = 0;
    while (copied < totalBytes) {
        int retries = (frame == 0) ? 3 : 1;
        for (int r = 0; r < retries; r++) {
            esp_task_wdt_reset();
            len = sendFileReq(invID, 0x06, dataFileID, frame, rx);
            if (len > 25 && rx[7] == 0x41 && rx[8] == 0x06) break;
            if (r + 1 < retries) delay(500);
        }
        frame++;
        if (frame == 1) {
            Serial.printf("[OPT] Frame0 (file 0x%02X) len:%d hex:", dataFileID, len);
            for (int i = 0; i < len && i < 25; i++) Serial.printf(" %02X", rx[i]);
            Serial.println();
        }
        if (len <= 25 || rx[7] != 0x41 || rx[8] != 0x06) break;
        int chunk = len - 13;
        if (copied + chunk > sizeof(rawFile)) chunk = sizeof(rawFile) - copied;
        memcpy(&rawFile[copied], &rx[13], chunk);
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

    int count = ((uint16_t)rawFile[23] << 8) | rawFile[22];
    if (count <= 0 || count > MAX_OPTIMIZERS) count = (copied - 24) / 26;
    if (24 + count * 26 > (int)copied) count = (copied - 24) / 26;

    for (int i = 0; i < count; i++) {
        uint8_t *p = &rawFile[24 + i * 26];
        optList[i].addr   = p[0];
        optList[i].power  = ((uint16_t)p[3] << 8) | p[2]; // [W * 10]
        optList[i].status = (p[9] & 0x80) ? 1 : 0;
        optList[i].u_in   = ((uint16_t)p[11] << 8) | p[10]; // [V * 10]
        optList[i].u_out  = ((uint16_t)p[15] << 8) | p[14]; // [V * 10]
        optList[i].i_out  = ((uint16_t)p[17] << 8) | p[16]; // [A * 100]
        optList[i].temp   = (int16_t)(((uint16_t)p[19] << 8) | p[18]); // [°C * 10] ze znakiem
        optList[i].energy = ((uint32_t)p[25] << 24) | ((uint32_t)p[24] << 16) | ((uint32_t)p[23] << 8) | p[22];
        Serial.printf("[OPT] #%d Addr:%u Stat:%u Uin:%.1fV Uout:%.1fV Iout:%.2fA Moc:%.1fW Temp:%.1fC E:%.2fkWh\n",
                      i + 1, optList[i].addr, optList[i].status,
                      optList[i].u_in / 10.0, optList[i].u_out / 10.0,
                      optList[i].i_out / 100.0, optList[i].power / 10.0,
   optList[i].temp / 10.0, optList[i].energy / 1000.0);
  }
  static bool infoDone = false;
  if (!infoDone) {
    uint8_t infoBuf[2200];
    int infoLen = readInvFile(invID, 0x45, infoBuf, sizeof(infoBuf));
    int recSz = (infoLen >= 24 + count * 82) ? 82 : 76;
    for (int i = 0; i < count && (24 + (i + 1) * recSz) <= infoLen; i++) {
      uint8_t *r = &infoBuf[24 + i * recSz];
      for (int j = 0; j < count; j++) {
        if (optList[j].addr == (((uint16_t)r[1] << 8) | r[0])) {
          memcpy(optList[j].sn, &r[2], 20); optList[j].sn[20] = '\0';
          optList[j].string_no = ((uint16_t)r[recSz - 3] << 8) | r[recSz - 4];
          optList[j].position  = ((uint16_t)r[recSz - 1] << 8) | r[recSz - 2];
        }
      }
    }
    if (infoLen > 24) infoDone = true;
  }
    optCountFound = count;
  lastOptPollTime = millis();
  lastOptInverterTime = ((uint32_t)rawFile[15] << 24) | ((uint32_t)rawFile[14] << 16) | ((uint32_t)rawFile[13] << 8) | rawFile[12];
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

