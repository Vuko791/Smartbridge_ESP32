#include "modbus_slave.h"
#include "modbus_master.h"
#include <WiFi.h>
#include <vector>
#include "calculations.h"

#define MAX_MODBUS_CLIENTS 5

static WiFiServer* modbusServer = nullptr;
static WiFiClient modbusClients[MAX_MODBUS_CLIENTS];

IPAddress lastModbusClientIP;
uint8_t lastClientID = 0;
uint16_t lastClientReg = 0;
uint16_t lastClientQty = 0;

void initModbusSlave(uint16_t port) {
  if (modbusServer != nullptr) {
    delete modbusServer;
  }
  modbusServer = new WiFiServer(port);
  modbusServer->begin();
  modbusServer->setNoDelay(true);
  Serial.printf("[MODBUS SLAVE] Serwer TCP uruchomiony na porcie %u\n", port);
}

static void processClientRequest(WiFiClient &client) {
  client.setNoDelay(true);
  client.setTimeout(1000);

  std::vector<uint8_t> req;
  req.reserve(260);
  uint32_t t0 = millis();

  while (millis() - t0 < 200) {
    while (client.available() && req.size() < 260) {
      req.push_back(client.read());
    }
    if (req.size() >= 12) break;
    delay(1);
  }

  if (req.size() < 12) return;

  uint8_t id = req.at(6);
  uint8_t fc = req.at(7);

  if (fc != 3) return;

  uint16_t reg = ((uint16_t)req.at(8) << 8) | req.at(9);
  uint16_t qty = ((uint16_t)req.at(10) << 8) | req.at(11);

  lastModbusClientIP = client.remoteIP();
  lastClientID  = id;
  lastClientReg = reg;
  lastClientQty = qty;

  if (qty == 0 || qty > MAX_BLOCK_SIZE) qty = MAX_BLOCK_SIZE;

  uint16_t data[MAX_BLOCK_SIZE];

  bool ok = getCachedRegisters(id, reg, data, qty);
  if (!ok) {
    ok = getVirtualRegisters(id, reg, data, qty);
  }

  if (!ok) {
    std::vector<uint8_t> err = {
      req.at(0), req.at(1), 0, 0, 0, 3,
      id, 0x83, 0x02
    };
    client.write(err.data(), err.size());
    client.flush();
    return;
  }

  uint16_t byteLen = qty * 2 + 3;
  std::vector<uint8_t> resp;
  resp.reserve(qty * 2 + 9);

  resp.push_back(req.at(0));
  resp.push_back(req.at(1));
  resp.push_back(0);
  resp.push_back(0);
  resp.push_back(byteLen >> 8);
  resp.push_back(byteLen & 0xFF);
  resp.push_back(id);
  resp.push_back(3);
  resp.push_back(qty * 2);

  for (int i = 0; i < qty; i++) {
    resp.push_back(data[i] >> 8);
    resp.push_back(data[i] & 0xFF);
  }

  client.write(resp.data(), resp.size());
  client.flush();
}

void handleModbusSlave() {
  if (modbusServer == nullptr) return;

  WiFiClient newClient = modbusServer->available();
  if (newClient) {
    for (int i = 0; i < MAX_MODBUS_CLIENTS; i++) {
      if (!modbusClients[i] || !modbusClients[i].connected()) {
        modbusClients[i] = newClient;
        modbusClients[i].setNoDelay(true);
        modbusClients[i].setTimeout(1000);
        break;
      }
    }
  }

  for (int i = 0; i < MAX_MODBUS_CLIENTS; i++) {
    if (modbusClients[i] && modbusClients[i].connected()) {
      if (modbusClients[i].available()) {
        processClientRequest(modbusClients[i]);
      }
    }
  }
}
