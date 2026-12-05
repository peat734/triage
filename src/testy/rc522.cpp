#include <Arduino.h>
#include <SPI.h>

#include "Config.h"

CzytnikBrelokow czytnik(RC522_CS, RC522_RST, BRELOKI);

void setup() {
    Serial.begin(115200);
    delay(1000);
    SPI.begin(SPI_SCK, SPI_MISO, SPI_MOSI, RC522_CS);
    czytnik.begin();
    Serial.printf("Wersja RC522: 0x%02X\n", czytnik.wersja());
    Serial.println("Przyloz brelok...");
}

void loop() {
    String uid = czytnik.nowyUid();
    if (uid.length() > 0) {
        const char* lekarz = czytnik.lekarz(uid);
        Serial.printf("UID: %s  ->  %s\n", uid.c_str(), lekarz ? lekarz : "nieznany brelok");
    }
    delay(100);
}
