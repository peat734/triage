#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SH110X.h>

// Test OLED 1,3" SH1106 (I2C) na bramce: skaner I2C + napis na ekranie.
// Podlaczenie: GND-GND, VCC-3V3, SDA-GPIO17, SCL-GPIO18.

constexpr int PIN_SDA = 17;
constexpr int PIN_SCL = 18;
constexpr uint8_t ADRES_OLED = 0x3C;

Adafruit_SH1106G ekran(128, 64, &Wire, -1);

void skanujI2C() {
  Serial.println("Skanuje I2C...");
  int znalezione = 0;
  for (uint8_t adres = 1; adres < 127; adres++) {
    Wire.beginTransmission(adres);
    if (Wire.endTransmission() == 0) {
      Serial.printf("  znaleziono urzadzenie: 0x%02X\n", adres);
      znalezione++;
    }
  }
  if (znalezione == 0) Serial.println("  nic nie znaleziono - sprawdz kable SDA/SCL i zasilanie");
}

void setup() {
  Serial.begin(115200);
  delay(1000);
  Wire.begin(PIN_SDA, PIN_SCL);
  skanujI2C();

  if (!ekran.begin(ADRES_OLED, true)) {
    Serial.println("OLED nie odpowiada pod 0x3C - jesli skaner pokazal 0x3D, zmien ADRES_OLED");
    return;
  }
  ekran.clearDisplay();
  ekran.setTextColor(SH110X_WHITE);
  ekran.setTextSize(2);
  ekran.setCursor(0, 0);
  ekran.println("TRIAGE");
  ekran.setTextSize(1);
  ekran.println();
  ekran.println("Test OLED dziala!");
  ekran.display();
  Serial.println("OLED OK - na ekranie powinno byc TRIAGE");
}

void loop() {
  static int licznik = 0;
  ekran.fillRect(0, 50, 128, 14, SH110X_BLACK);
  ekran.setCursor(0, 54);
  ekran.printf("licznik: %d", licznik++);
  ekran.display();
  delay(1000);
}
