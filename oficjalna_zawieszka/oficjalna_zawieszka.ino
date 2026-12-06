#include <SPI.h>
#include <esp_system.h>

#include "czujniki.h"
#include "ekran.h"
#include "ledbuzzer.h"
#include "lora.h"
#include "nfc.h"
#include "przyciski.h"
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

int wezwanie = WEZWANIE_BRAK;
bool noweWezwanie = false;
bool wezwanieDotarlo = false;

static constexpr unsigned long CZAS_NA_OTWARCIE_MONITORA_MS = 2000;

static const char* powodResetu() {
  switch (esp_reset_reason()) {
    case ESP_RST_POWERON: return "wlaczenie zasilania";
    case ESP_RST_EXT: return "przycisk RESET";
    case ESP_RST_SW: return "restart programowy / wgranie kodu";
    case ESP_RST_PANIC: return "BLAD PROGRAMU (panic)";
    case ESP_RST_INT_WDT:
    case ESP_RST_TASK_WDT:
    case ESP_RST_WDT: return "WATCHDOG - cos zawieszalo petle";
    case ESP_RST_BROWNOUT: return "SPADEK NAPIECIA (brownout) - slabe zasilanie";
    case ESP_RST_DEEPSLEEP: return "wybudzenie";
    default: return "inny";
  }
}

void setup() {
  Serial.begin(115200);
  unsigned long start = millis();
  while (!Serial && millis() - start < CZAS_NA_OTWARCIE_MONITORA_MS) {
  }
  Serial.printf("\n=== ZAWIESZKA %s === start: %s\n", ID_ZAWIESZKI, powodResetu());
  SPI.begin(PIN_SPI_SCK, PIN_SPI_MISO, PIN_SPI_MOSI);
  przyciskiStart();
  ledBuzzerStart();
  czujnikiStart();
  loraStart();
  nfcStart();
  ekranStart();
}

void loop() {
  przyciskiObsluga();
  czujnikiOdczyt();
  nfcSprawdz();
  loraObsluga();
  ledBuzzerObsluga();
  ekranObsluga();
}
