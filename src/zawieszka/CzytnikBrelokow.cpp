#include "CzytnikBrelokow.h"

CzytnikBrelokow::CzytnikBrelokow(uint8_t cs, uint8_t rst, const std::vector<Brelok>& breloki)
    : czytnik(cs, rst), breloki(breloki) {}

void CzytnikBrelokow::begin() {
    czytnik.PCD_Init();
}

uint8_t CzytnikBrelokow::wersja() {
    return czytnik.PCD_ReadRegister(MFRC522::VersionReg);
}

String CzytnikBrelokow::nowyUid() {
    if (!czytnik.PICC_IsNewCardPresent() || !czytnik.PICC_ReadCardSerial()) {
        return "";
    }
    String uid;
    char bajt[3];
    for (uint8_t i = 0; i < czytnik.uid.size; i++) {
        snprintf(bajt, sizeof(bajt), "%02X", czytnik.uid.uidByte[i]);
        uid += bajt;
    }
    czytnik.PICC_HaltA();
    return uid;
}

const char* CzytnikBrelokow::lekarz(const String& uid) const {
    for (const Brelok& brelok : breloki) {
        if (uid == brelok.uid) {
            return brelok.lekarz;
        }
    }
    return nullptr;
}
