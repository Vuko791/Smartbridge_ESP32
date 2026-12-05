#pragma once
#include <Arduino.h>

// Uruchomienie serwera WWW na porcie z konfiguracji (domyślnie 80)
void initWebServer();

// Obsługa żądań HTTP w pętli głównej loop()
void handleWebServer();
