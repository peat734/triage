// =====================================================================
//  lora_lekarz.h – BRAMKA LEKARZA (Triage BHL 2026)
//  Tu są ustawienia (radio, piny, czasy) i funkcje dla strony na tablet.
// =====================================================================
#pragma once
#include <Arduino.h>

<<<<<<< HEAD
// ---------------- RADIO: odkomentuj JEDNO (to samo co w zawieszce!) ----------------
#define RADIO_RA02        // Ai-Thinker Ra-02, SX1278, 433 MHz, SPI (testy)
//#define RADIO_E220      // Ebyte E220-900T22D, 868 MHz, UART (docelowo)

// ---------------- czasy (ms) i limity ----------------
#define CMD_RETRY_MS      3000   // powtórka komendy bez potwierdzenia
#define CMD_MAX_TRIES       10   // potem "nie dotarło"
#define NO_SIGNAL_MS     60000   // "brak sygnału", gdy zawieszka milczy > 60 s
#define MAX_PATIENTS        16
#define MAX_PENDING         16
#define MAX_TEXT_LEN        40   // max długość imienia/nazwiska i miejsca

// ---------------- Ra-02 (identycznie w zawieszce) ----------------
#define RA02_FREQ      433E6
#define RA02_SF            9
#define RA02_BW        125E3
#define RA02_SYNCWORD   0x12
#define RA02_TXPOWER      10

// ---------------- piny ESP32-S3 (N16R8: nie używać GPIO 35–37!) ----------------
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
#else   // gdyby bramka była na ESP32 WROOM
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

namespace lekarz {

struct Pacjent {
  bool used = false;
  String id;
  int hr = 0, spo2 = 0;
  float temp = 0;
  int wynik = 0;
  int alarm = 0;           // 0 brak, 1 pogorszenie, 3 popraw czujnik
  int bateria = 0;
  String sprawdzil = "-";
  char kolor = '-';        // ustawiany dopiero po potwierdzeniu przez zawieszkę
  String imie, miejsce;    // j.w.
  uint32_t ostatnio = 0;   // millis() ostatniej wiadomości
  int rssi = 0;
  uint32_t pakiety = 0;
};

extern Pacjent pacjenci[MAX_PATIENTS];

// ---- reakcje (podpina O3: strona, buzzer w bramce) ----
extern void (*onZmiana)(const Pacjent& p);                       // nowe dane pacjenta
extern void (*onAlarm)(const Pacjent& p);                        // nowy alarm
extern void (*onPotwierdzone)(const String& id, const String& komenda);
extern void (*onNieDotarlo)(const String& id, const String& komenda);

// ---- start i praca ----
void begin();    // w setup()
void update();   // w loop(), jak najczęściej

// ---- komendy dla tabletu (wracają od razu, wysyłka i powtórki w tle) ----
bool wyslijKolor(const String& id, char kolor);   // 'G' 'Y' 'R' 'K'
bool wyslijDane(const String& id, const String& imie, const String& miejsce);
bool wyslijZnajdz(const String& id);
bool wyslijStop(const String& id);

bool czyOnline(const Pacjent& p);
bool czeka(const String& id, const String& komenda);   // komenda jeszcze bez potwierdzenia
const char* nazwaKoloru(char kolor);

}  // namespace lekarz
=======
#include <Arduino.h>

// LoRa bramki, zgodna z testy/test_zawieszka_lora_v2:
//  odbiera pomiary "TRI;P1;nr;..." i przekazuje je stronie,
//  potwierdza je "TRI;P1;ACK;nr",
//  wysyla komendy z tabletu (KOLOR, DANE, ZNAJDZ) i powtarza je, az zawieszka odpowie "TRI;P1;OK;..."

void loraStart();
void loraObsluga();
>>>>>>> bramka
