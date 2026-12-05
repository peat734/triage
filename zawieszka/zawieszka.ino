#include <SPI.h>

#include "czujniki.h"
#include "ekran.h"
#include "ledbuzzer.h"
#include "lora.h"
#include "nfc.h"
#include "wspolne.h"

constexpr uint32_t CZESTOTLIWOSC_CPU_MHZ = 80;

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

void setup() {
  setCpuFrequencyMhz(CZESTOTLIWOSC_CPU_MHZ);
  Serial.begin(115200);
  Serial.printf("[zawieszka] CPU: %u MHz\n", getCpuFrequencyMhz());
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
