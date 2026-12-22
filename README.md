# SmartBridge ESP32 (Huawei SUN2000 / SDongle / Luna2000)

Zaawansowana bramka komunikacyjna (Modbus TCP Master/Slave) oraz lokalny serwer monitoringu WWW oparty na mikrokontrolerze **ESP32**. Urządzenie odpytuje falowniki fotowoltaiczne **Huawei SUN2000**, licznik energii **DTSU666-H**, moduł **SDongle** oraz magazyn energii **Luna2000**, buforuje odczytane rejestry i udostępnia je jednocześnie do 5 klientom zewnętrznym (np. Home Assistant, Node-RED, PLC, PVTerminal) bez przeciążania SDongle.

---

## Główne funkcje

* **Modbus TCP Master & Slave (Bufor/Cache):** Jedno połączenie z Huawei SDongle (ID 100) i udostępnianie danych do 5 niezależnych klientów po lokalnym porcie TCP 502.
* **Pełny monitoring instalacji w czasie rzeczywistym (SPA WWW):**
  * **Falowniki SUN2000:** moce czynne AC, moce osobno dla stringów PV1 i PV2, napięcia i prądy DC/AC (L1–L3), uzyski dzienne i całkowite, temperatury oraz godziny startu/stopu.
  * **Magazyn energii Luna2000:** stan pracy, SOC [%], moc ładowania/rozładowania, napięcie, prąd, temperatura oraz dzienne bilanse energii.
  * **Licznik sieciowy DTSU666-H:** odczyt bezpośredni przez falownik ID 1 (moce fazowe L1–L3, napięcia, prądy, moc bierna, import/eksport energii oraz częstotliwość sieci).
  * **Bilans SDongle:** podgląd rejestrów 37498–37517 (produkcja, zużycie domu, sieć, bateria).
  * **Optymalizatory mocy PV (SUN2000-450W-P / 600W-P):** bezpośredni odczyt binarnego pliku historii (0x41 / 0x44, format V101) z falownika co 5 minut z automatyczną pauzą nocną, prezentacja napięć wejściowych/wyjściowych, prądu, mocy, temperatury i energii całkowitej na stronie WWW (wraz z czasem odczytu ESP32 i czasem pomiaru falownika) oraz mapowanie pod wirtualne rejestry Modbus TCP (50000+).

* **Tryb pełnoekranowy (Kiosk / INFO):** Dedykowany widok bez paska nawigacji (`/?kiosk=1`) idealny na tablet lub ekran statusowy.
* **Trwała konfiguracja w pamięci Flash (LittleFS):** Zapis ustawień sieciowych, adresów IP i listy urządzeń w `/config.json` oraz możliwość pobrania i przywrócenia kopii zapasowej JSON.
* **Bezprzewodowe aktualizacje (OTA):** Obsługa wgrywania kodu (`firmware.bin`) oraz interfejsu WWW (`littlefs.bin`) po Wi-Fi lub z poziomu przeglądarki.
* **Watchdog komunikacji i czas NTP:** Automatyczna synchronizacja zegara z serwerami NTP, historia restartów z ostatnich 30 dni oraz sprzętowy przycisk resetu (3 s – tryb AP, 10 s – ustawienia fabryczne).
* **Tryb pełnoekranowy (Kiosk / INFO):** Dedykowany widok bez paska nawigacji (`/?kiosk=1`) idealny na tablet lub ekran statusowy.
* **Czujniki temperatury DS18B20:** (obsługa do 8 sztuk na magistrali 1-Wire / GPIO 16, własne nazwy, korekta offsetu w WWW oraz wystawienie pod rejestrami Modbus 51000+).
---

## Sprzęt i środowisko

* **Mikrokontroler:** ESP32 (`esp32dev` / ESP32-D0WD-V3)
* **Środowisko programistyczne:** PlatformIO (Arduino Framework)
* **Piny sprzętowe:** GPIO 16 (magistrala 1-Wire dla czujników DS18B20), GPIO 33 (przycisk RESET) oraz GPIO 2 (dioda statusu)
* **Kluczowe biblioteki:** `ArduinoJson` (v7), `LittleFS`, `WebServer`, `ArduinoOTA`, `ESPmDNS`

---

## Mapa obsługiwanych rejestrów Modbus TCP

| Urządzenie | Domyślne ID Slave | Odczytywane bloki rejestrów | Uwagi |
| :--- | :---: | :--- | :--- |
| **SDongle Huawei** | `100` | `37498–37517` | Bilans mocy domu, sieci, PV i magazynu |
| **Falownik 1 (Master)** | `1` | `30000`, `30070`, `32000`, `32016`, `32064`, `32090`, `37100` | Udostępnia również dane z licznika DTSU666-H |
| **Falownik 2 (Slave)** | `2` | `30000`, `30070`, `32000`, `32016`, `32064`, `32090` | Pełne parametry pracy drugiego falownika |
| **Licznik DTSU666-H** | `1` | `37100–37138` | Kopiowane automatycznie z bloków falownika ID 1 |
| **Magazyn Luna2000** | `1` | `37000–37024`, `37760–37769` | Wymaga włączenia w konfiguracji urządzeń |
| **Optymalizatory PV** | `200` | `50000, 50010–50509` | 50000 = liczba optymalizatorów; każdy kolejny co 10 rejestrów od 50010 (status, U_in, U_out, I_out, moc, temp, energia) |
| **Obliczenia zbiorcze ESP32** | `200` | `45000–45009` | średnie napięcie/prąd DC ID1, sumy mocy DC/AC i moc licznika |
| **Czujniki DS18B20** | `200` | `51000` | 51000-liczba czujników, oraz 51001–51075 co 10 rejestrów: temperatura ×10, status, licznik błędów, wiek odczytu, offset ×10 |
---

## Instalacja i pierwsze uruchomienie

1. **Sklonuj repozytorium** i otwórz folder projektu w VS Code z rozszerzeniem **PlatformIO**.
2. **Skonfiguruj dane Wi-Fi:** Utwórz plik `src/secrets.h` na podstawie szablonu (zdefiniuj `SECRET_WIFI_SSID` oraz `SECRET_WIFI_PASS`).
3. **Wgraj oprogramowanie oraz system plików:**
   * Wybierz środowisko `esp32dev_usb` (pierwsze wgranie po kablu) lub `esp32dev_ota` (kolejne aktualizacje po Wi-Fi).
   * Uruchom zadanie **Upload** (wgrywa kod programu).
   * Uruchom zadanie **Upload Filesystem Image** (wgrywa pliki `index.html` i `app.js` do pamięci LittleFS).
4. **Logowanie do panelu WWW:**
   * Otwórz w przeglądarce adres IP urządzenia (domyślnie `http://192.168.1.50` lub `http://smartbridge.local`).
   * Domyślne dane logowania: użytkownik `admin`, hasło `admin` (zalecana zmiana w zakładce *Administracja*).
   * Domyślne IP SDongle to 192.168.1.130 (do zmiany w zakładce Ustawienia Bridge Modbus), a plik src/secrets.h jest ignorowany przez Gita (.gitignore), więc każdy użytkownik tworzy własny przed pierwszym zbudowaniem projektu.
---

## Endpointy API

* `GET /api/all` – pełne dane wszystkich urządzeń, obliczone sumy mocy oraz aktualna konfiguracja w formacie JSON (odświeżane co 5 s).
* `GET /api/status` – diagnostyka systemu, czas NTP, siła sygnału Wi-Fi (RSSI), stan połączenia z SDongle oraz historia restartów.
* `GET /api/backup` – pobranie pliku kopii zapasowej `config.json`.