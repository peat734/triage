#include <MFRC522.h>
#include <SPI.h>

constexpr int PIN_SPI_SCK = 12;
constexpr int PIN_SPI_MOSI = 11;
constexpr int PIN_SPI_MISO = 13;
constexpr int PIN_RC522_CS = 15;
constexpr int PIN_RC522_RST = 16;

MFRC522 czytnik(PIN_RC522_CS, PIN_RC522_RST);

void setup() {
  Serial.begin(115200);
  delay(1000);
  SPI.begin(PIN_SPI_SCK, PIN_SPI_MISO, PIN_SPI_MOSI);
  czytnik.PCD_Init();
  Serial.printf("RC522 wersja: 0x%02X\n", czytnik.PCD_ReadRegister(MFRC522::VersionReg));
  Serial.println("Przyloz brelok...");
}

void loop() {
  if (czytnik.PICC_IsNewCardPresent() && czytnik.PICC_ReadCardSerial()) {
    Serial.print("UID: ");
    for (byte i = 0; i < czytnik.uid.size; i++) {
      Serial.printf("%02X", czytnik.uid.uidByte[i]);
    }
    Serial.println();
    czytnik.PICC_HaltA();
  }
  delay(100);
}
