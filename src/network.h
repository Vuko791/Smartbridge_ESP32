#pragma once
#include <Arduino.h>

// Uruchomienie WiFi, mDNS oraz synchronizacji czasu NTP
void initNetwork();

// Funkcja wywoływana w głównej pętli loop() - pilnuje, czy WiFi nie rozłączyło
void handleNetwork();

// Pomocnicza funkcja zwracająca aktualny czas jako tekst (np. "2026-11-23 10:15:00")
String getFormattedTime();

int getWiFiRSSI();