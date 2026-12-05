#include <Arduino.h>
#include <Wire.h>

#include "Config.h"
#include "czujniki/Adxl345.h"

Adxl345 akcelerometr(Wire);

void wypiszAdresyI2C() {
    Serial.print("Adresy I2C:");
    for (uint8_t adres = 1; adres < 127; adres++) {
        Wire.beginTransmission(adres);
        if (Wire.endTransmission() == 0) {
            Serial.printf(" 0x%02X", adres);
        }
    }
    Serial.println();
}

void setup() {
    Serial.begin(115200);
    delay(1000);
    Wire.begin(I2C_SDA, I2C_SCL);
    wypiszAdresyI2C();
    if (!akcelerometr.begin()) {
        Serial.println("Pod adresem 0x53 nie ma ADXL345");
        while (true) {
            delay(1000);
        }
    }
    Serial.println("ADXL345 OK");
}

void loop() {
    Przyspieszenie a = akcelerometr.odczytaj();
    Serial.printf("x=%+.3f  y=%+.3f  z=%+.3f  [g]\n", a.x, a.y, a.z);
    delay(200);
}
