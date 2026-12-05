// =====================================================================
//  lora_pacjent.h – ZAWIESZKA PACJENTA (Triage BHL 2026)
//  Tu są ustawienia (radio, piny, czasy) i funkcje dla reszty zespołu.
// =====================================================================
#pragma once
#include <Arduino.h>

// ---------------- RADIO: odkomentuj JEDNO (to samo co w bramce!) ----------------
#define RADIO_RA02        // Ai-Thinker Ra-02, SX1278, 433 MHz, SPI (testy)
//#define RADIO_E220      // Ebyte E220-900T22D, 868 MHz, UART (docelowo)

// ---------------- ID zawieszki (zmiana w terminalu: "id P3") ----------------
#define PATIENT_DEFAULT_ID "P1"

// ---------------- czasy (ms) ----------------
#define SEND_INTERVAL_MS   20000   // zwykła wysyłka co 20 s ...
#define SEND_JITTER_MS      5000   // ... + losowo 0–5 s
#define MIN_GAP_MS          1000   // min. odstęp między nadawaniami
#define URGENT_RETRY_MS     3000   // powtórka alarmu / NFC bez potwierdzenia
#define URGENT_MAX_TRIES       5

// ---------------- Ra-02 (identycznie w bramce) ----------------
#define RA02_FREQ      433E6
#define RA02_SF            9
#define RA02_BW        125E3
#define RA02_SYNCWORD   0x12
#define RA02_TXPOWER      10       // dBm, limit 433 MHz w UE

// ---------------- piny ----------------
#if defined(CONFIG_IDF_TARGET_ESP32S3)
  #define PIN_LORA_SCK  12
  #define PIN_LORA_MISO 13
  #define PIN_LORA_MOSI 11
  #define PIN_LORA_NSS  10
  #define PIN_LORA_RST   9
  #define PIN_LORA_DIO0 14
  #define PIN_E220_RX   18   // ESP RX <- TXD modułu
  #define PIN_E220_TX   17   // ESP TX -> RXD modułu
  #define PIN_E220_M0    5
  #define PIN_E220_M1    6
  #define PIN_E220_AUX   7
#else   // ESP32 DevKit WROOM-32
  #define PIN_LORA_SCK  18
  #define PIN_LORA_MISO 19
  #define PIN_LORA_MOSI 23
  #define PIN_LORA_NSS   5
  #define PIN_LORA_RST  14
  #define PIN_LORA_DIO0 26
  #define PIN_E220_RX   16
  #define PIN_E220_TX   17
  #define PIN_E220_M0   21
  #define PIN_E220_M1   22
  #define PIN_E220_AUX   4
#endif

namespace pacjent {

struct Stan {
  String id = PATIENT_DEFAULT_ID;
  int hr = 0, spo2 = 0;     // 0 = brak pomiaru
  float temp = 0;
  int wynik = 0;            // wynik ryzyka NEWS2
  int alarm = 0;            // 0 brak, 1 pogorszenie, 3 popraw czujnik
  int bateria = 100;
  String sprawdzil = "-";   // ID breloka, który ostatnio sprawdził
  char kolor = '-';         // G zielony, Y żółty, R czerwony, K czarny
  String imie = "", miejsce = "";
  bool szukany = false;
};
extern Stan stan;

// ---- reakcje na komendy z bramki (podpina O4: LED, buzzer, e-papier) ----
extern void (*onKolor)(char kolor);
extern void (*onDane)(const String& imie, const String& miejsce);
extern void (*onZnajdz)(bool aktywne);

// ---- start i praca ----
void begin();    // w setup()
void update();   // w loop(), jak najczęściej, bez długich delay()

// ---- funkcje dla O1 (czujniki) i O4 (brelok) ----
void ustawPomiary(int hr, int spo2, float temp, int wynik, int bateria);
void ustawAlarm(int poziom);              // wysyła od razu przy zmianie na 1 lub 3
void sprawdzony(const String& kto);       // przyłożony brelok, np. "L1"
void wyslijTeraz();

const char* nazwaKoloru(char kolor);

}  // namespace pacjent
