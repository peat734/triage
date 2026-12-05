#include "Adxl345.h"

Adxl345::Adxl345(TwoWire& i2c, uint8_t adres) : i2c(i2c), adres(adres) {}

bool Adxl345::begin() {
    uint8_t id = 0;
    if (!czytaj(REJESTR_ID, &id, 1) || id != ID_UKLADU) {
        return false;
    }
    zapisz(FORMAT_DANYCH, PELNA_ROZDZIELCZOSC);
    zapisz(CZESTOTLIWOSC, CZESTOTLIWOSC_100HZ);
    zapisz(ZASILANIE, POMIAR);
    return true;
}

Przyspieszenie Adxl345::odczytaj() {
    uint8_t dane[6] = {};
    czytaj(DANE, dane, sizeof(dane));
    auto os = [&](int i) { return int16_t(dane[i + 1] << 8 | dane[i]) * G_NA_JEDNOSTKE; };
    return {os(0), os(2), os(4)};
}

void Adxl345::zapisz(uint8_t rejestr, uint8_t wartosc) {
    i2c.beginTransmission(adres);
    i2c.write(rejestr);
    i2c.write(wartosc);
    i2c.endTransmission();
}

bool Adxl345::czytaj(uint8_t rejestr, uint8_t* bufor, uint8_t ile) {
    i2c.beginTransmission(adres);
    i2c.write(rejestr);
    if (i2c.endTransmission(false) != 0 || i2c.requestFrom(adres, ile) != ile) {
        return false;
    }
    for (uint8_t i = 0; i < ile; i++) {
        bufor[i] = i2c.read();
    }
    return true;
}
