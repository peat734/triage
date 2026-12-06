#include "nfc.h"

#include <MFRC522.h>

#include <vector>

#include "wspolne.h"

struct Brelok {
  const char* uid;
  const char* lekarz;
};

static const std::vector<Brelok> BRELOKI = {
  {"B4EBCCE5", "L1"},
};

static constexpr unsigned long CZAS_WYCISZENIA_MS = 5UL * 60UL * 1000UL;
static constexpr unsigned long ODSTEP_SPRAWDZANIA_MS = 200;

static MFRC522 czytnik(PIN_RC522_CS, PIN_RC522_RST);
static unsigned long ostatnieSprawdzenie = 0;
static unsigned long chwilaSprawdzenia = 0;

bool alarmWyciszony() {
  return wyciszenieDo != 0 && (long)(wyciszenieDo - millis()) > 0;
}

unsigned long nfcChwilaSprawdzenia() {
  return chwilaSprawdzenia;
}

static String odczytajUid() {
  if (!czytnik.PICC_IsNewCardPresent() || !czytnik.PICC_ReadCardSerial()) {
    return "";
  }
  String uid;
  char bajt[3];
  for (byte i = 0; i < czytnik.uid.size; i++) {
    snprintf(bajt, sizeof(bajt), "%02X", czytnik.uid.uidByte[i]);
    uid += bajt;
  }
  czytnik.PICC_HaltA();
  return uid;
}

static const char* lekarzBreloka(const String& uid) {
  for (const Brelok& brelok : BRELOKI) {
    if (uid == brelok.uid) {
      return brelok.lekarz;
    }
  }
  return nullptr;
}

void nfcStart() {
  czytnik.PCD_Init();
  Serial.printf("RC522 wersja: 0x%02X\n", czytnik.PCD_ReadRegister(MFRC522::VersionReg));
}

void nfcSprawdz() {
  if (millis() - ostatnieSprawdzenie < ODSTEP_SPRAWDZANIA_MS) {
    return;
  }
  ostatnieSprawdzenie = millis();

  String uid = odczytajUid();
  if (uid.length() == 0) {
    return;
  }
  const char* lekarz = lekarzBreloka(uid);
  if (lekarz == nullptr) {
    Serial.printf("Nieznany brelok: %s\n", uid.c_str());
    return;
  }
  sprawdzil = lekarz;
  wyciszenieDo = millis() + CZAS_WYCISZENIA_MS;
  wynikPrzyWyciszeniu = wynik;
  szukanie = false;
  chwilaSprawdzenia = millis();
  if (wezwanie != WEZWANIE_BRAK) {
    wezwanie = WEZWANIE_BRAK;
    wezwanieDotarlo = false;
    noweWezwanie = true;
    Serial.println("Lekarz przy pacjencie - wezwanie zakonczone");
  }
  Serial.printf("Brelok %s: %s\n", uid.c_str(), lekarz);
}
