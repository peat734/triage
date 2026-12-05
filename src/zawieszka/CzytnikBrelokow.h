#pragma once

#include <Arduino.h>
#include <MFRC522.h>
#include <vector>

struct Brelok {
    const char* uid;
    const char* lekarz;
};

class CzytnikBrelokow {
public:
    CzytnikBrelokow(uint8_t cs, uint8_t rst, const std::vector<Brelok>& breloki);
    void begin();
    uint8_t wersja();
    String nowyUid();
    const char* lekarz(const String& uid) const;

private:
    MFRC522 czytnik;
    const std::vector<Brelok>& breloki;
};
