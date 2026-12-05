#pragma once

#include <Wire.h>

struct Przyspieszenie {
    float x;
    float y;
    float z;
};

class Adxl345 {
public:
    static constexpr uint8_t ADRES = 0x53;

    explicit Adxl345(TwoWire& i2c, uint8_t adres = ADRES);
    bool begin();
    Przyspieszenie odczytaj();

private:
    static constexpr uint8_t ID_UKLADU = 0xE5;
    static constexpr uint8_t REJESTR_ID = 0x00;
    static constexpr uint8_t CZESTOTLIWOSC = 0x2C;
    static constexpr uint8_t ZASILANIE = 0x2D;
    static constexpr uint8_t FORMAT_DANYCH = 0x31;
    static constexpr uint8_t DANE = 0x32;

    static constexpr uint8_t CZESTOTLIWOSC_100HZ = 0x0A;
    static constexpr uint8_t POMIAR = 0x08;
    static constexpr uint8_t PELNA_ROZDZIELCZOSC = 0x08;
    static constexpr float G_NA_JEDNOSTKE = 0.0039f;

    TwoWire& i2c;
    uint8_t adres;

    void zapisz(uint8_t rejestr, uint8_t wartosc);
    bool czytaj(uint8_t rejestr, uint8_t* bufor, uint8_t ile);
};
