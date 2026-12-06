#include <SPI.h>

#include "czujniki.h"
#include "ekran.h"
#include "ledbuzzer.h"
#include "lora.h"
#include "nfc.h"
#include "wspolne.h"

int tetno = -1;
int spo2 = -1;
float temperatura = NAN;
int wynik = -1;
int kodAlarmu = 0;
int stanTemp = 0;
bool nowyAlarm = false;

char kolor = '-';
unsigned long wyciszenieDo = 0;
int wynikPrzyWyciszeniu = -1;
bool szukanie = false;
String sprawdzil = "";
String imie = "";
String miejsce = "";

static constexpr unsigned long CZAS_NA_OTWARCIE_MONITORA_MS = 2000;

void setup() {
  Serial.begin(115200);
  unsigned long start = millis();
  while (!Serial && millis() - start < CZAS_NA_OTWARCIE_MONITORA_MS) {
  }
  Serial.println("=== TEST ZAWIESZKI: czujniki + LoRa + e-papier + NFC + LED + buzzer ===");
  SPI.begin(PIN_SPI_SCK, PIN_SPI_MISO, PIN_SPI_MOSI);
  czujnikiStart();
  loraStart();
  nfcStart();
  ledBuzzerStart();
  ekranStart();
}

void loop() {
  czujnikiOdczyt();
  nfcSprawdz();
  loraObsluga();
  ledBuzzerObsluga();
  ekranObsluga();
}
