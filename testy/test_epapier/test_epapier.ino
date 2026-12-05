#include <Fonts/FreeSans9pt7b.h>
#include <Fonts/FreeSansBold18pt7b.h>
#include <GxEPD2_BW.h>
#include <SPI.h>

constexpr int PIN_SPI_SCK = 12;
constexpr int PIN_SPI_MOSI = 11;
constexpr int PIN_SPI_MISO = 13;
constexpr int PIN_EPAPIER_CS = 10;
constexpr int PIN_EPAPIER_DC = 14;
constexpr int PIN_EPAPIER_RST = 42;
constexpr int PIN_EPAPIER_BUSY = 41;

using Sterownik = GxEPD2_290_T94_V2;

GxEPD2_BW<Sterownik, Sterownik::HEIGHT> ekran(
    Sterownik(PIN_EPAPIER_CS, PIN_EPAPIER_DC, PIN_EPAPIER_RST, PIN_EPAPIER_BUSY));

void setup() {
  Serial.begin(115200);
  delay(1000);
  SPI.begin(PIN_SPI_SCK, PIN_SPI_MISO, PIN_SPI_MOSI);
  ekran.init(115200, true, 2, false);
  ekran.setRotation(1);

  Serial.println("Rysuje...");
  ekran.setFullWindow();
  ekran.firstPage();
  do {
    ekran.fillScreen(GxEPD_WHITE);
    ekran.drawRect(0, 0, ekran.width(), ekran.height(), GxEPD_BLACK);
    ekran.fillRect(0, 30, ekran.width(), 40, GxEPD_BLACK);
    ekran.setTextColor(GxEPD_WHITE);
    ekran.setFont(&FreeSansBold18pt7b);
    ekran.setCursor(70, 62);
    ekran.print("TRIAGE");
    ekran.setTextColor(GxEPD_BLACK);
    ekran.setFont(&FreeSans9pt7b);
    ekran.setCursor(8, 20);
    ekran.print("Test e-papieru");
    ekran.setCursor(8, 100);
    ekran.printf("%dx%d px, ramka na krawedziach", ekran.width(), ekran.height());
  } while (ekran.nextPage());
  ekran.powerOff();
  Serial.println("Gotowe");
}

void loop() {
}
