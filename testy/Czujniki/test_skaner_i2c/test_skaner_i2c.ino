#include <Wire.h>

const int PIN_SDA_TEMP = 21;
const int PIN_SCL_TEMP = 22;
const int PIN_SDA_PULS = 5;
const int PIN_SCL_PULS = 18;
const uint32_t CZESTOTLIWOSC_I2C = 100000;
const unsigned long OKRES_SKANOWANIA_MS = 3000;

unsigned long ostatnieSkanowanie = 0;

void skanuj(TwoWire &magistrala, const char *nazwa) {
  Serial.printf("%s:\n", nazwa);
  int znalezione = 0;
  for (byte adres = 1; adres < 127; adres++) {
    magistrala.beginTransmission(adres);
    if (magistrala.endTransmission() == 0) {
      Serial.printf("  Znaleziono: 0x%02X\n", adres);
      znalezione++;
    }
  }
  if (znalezione == 0) Serial.println("  Nic nie ma. Sprawdz kable.");
}

void setup() {
  Serial.begin(115200);
  Wire.begin(PIN_SDA_TEMP, PIN_SCL_TEMP, CZESTOTLIWOSC_I2C);
  Wire1.begin(PIN_SDA_PULS, PIN_SCL_PULS, CZESTOTLIWOSC_I2C);
}

void loop() {
  if (millis() - ostatnieSkanowanie < OKRES_SKANOWANIA_MS) return;
  ostatnieSkanowanie = millis();
  skanuj(Wire, "Temperatura (D21, D22), oczekiwane 0x49");
  skanuj(Wire1, "Puls (D5, D18), oczekiwane 0x57");
}
