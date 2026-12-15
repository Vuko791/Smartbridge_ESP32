#pragma once
#include <Arduino.h>

#define MAX_DS_SENSORS 8
#define PIN_DS18B20 16  // Temperatura

struct DsSensorData {
    bool active;
    String address;
    String name;
    float offset;
    float temp;
    String lastReadTime;
    uint32_t lastReadMillis;
    bool ok;
    uint32_t errors;
};

extern DsSensorData dsSensors[MAX_DS_SENSORS];
extern int dsSensorCount;

void initDS18B20();
void handleDS18B20();
void applySavedDS18B20Config();