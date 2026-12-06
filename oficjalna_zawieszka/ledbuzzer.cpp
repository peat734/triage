#include "ledbuzzer.h"

#include <Adafruit_NeoPixel.h>

#include "nfc.h"
#include "wspolne.h"

static constexpr int LICZBA_DIOD = 8;
static constexpr uint8_t BUZZER_WLACZ = LOW;
static constexpr uint8_t BUZZER_WYLACZ = HIGH;

static constexpr unsigned long SZUKANIE_OKRES_MS = 200;
static constexpr unsigned long SZUKANIE_PISK_MS = 100;
static constexpr unsigned long ALARM_OKRES_MS = 1000;
static constexpr unsigned long ALARM_SERIA_MS = 600;
static constexpr unsigned long ALARM_TAKT_MS = 200;
static constexpr unsigned long ALARM_PISK_MS = 100;
static constexpr unsigned long CZUJNIK_OKRES_MS = 3000;
static constexpr unsigned long CZUJNIK_PISK_MS = 80;
static constexpr unsigned long CZUJNIK_MIGANIE_MS = 500;
static constexpr unsigned long SOS_TAKT_MS = 150;
static constexpr unsigned long SOS_OKRES_MS = 1000;
static constexpr unsigned long SOS_SERIA_MS = 900;
static constexpr unsigned long SOS_PO_ACK_TAKT_MS = 500;
static constexpr unsigned long SOS_PO_ACK_OKRES_MS = 2000;
static constexpr unsigned long SOS_PO_ACK_PISK_MS = 120;
static constexpr unsigned long WEZWANIE_TAKT_MS = 300;
static constexpr unsigned long WEZWANIE_OKRES_MS = 1000;
static constexpr unsigned long WEZWANIE_PISK_MS = 80;
static constexpr unsigned long WEZWANIE_PO_ACK_TAKT_MS = 1000;
static constexpr unsigned long POTWIERDZENIE_MS = 400;
static constexpr unsigned long POTWIERDZENIE_PISK_MS = 80;
static constexpr unsigned long POTWIERDZENIE_PRZERWA_MS = 160;

static Adafruit_NeoPixel listwa(LICZBA_DIOD, PIN_LED, NEO_GRB + NEO_KHZ800);

static const uint32_t CZERWONY_MOCNY = Adafruit_NeoPixel::Color(255, 0, 0);
static const uint32_t NIEBIESKI_MOCNY = Adafruit_NeoPixel::Color(0, 0, 255);
static const uint32_t NIEBIESKI_SLABY = Adafruit_NeoPixel::Color(0, 0, 60);
static const uint32_t ZIELONY_SLABY = Adafruit_NeoPixel::Color(0, 40, 0);
static const uint32_t ZOLTY_SLABY = Adafruit_NeoPixel::Color(40, 28, 0);
static const uint32_t CZERWONY_SLABY = Adafruit_NeoPixel::Color(40, 0, 0);
static const uint32_t FIOLETOWY_SLABY = Adafruit_NeoPixel::Color(12, 0, 24);
static const uint32_t BIALY_MOCNY = Adafruit_NeoPixel::Color(255, 255, 255);
static const uint32_t ZOLTY_MOCNY = Adafruit_NeoPixel::Color(255, 160, 0);
static const uint32_t ZGASZONY = 0;

enum class Tryb { Sos, Szukanie, Alarm, Wezwanie, PoprawCzujnik, Kolor };

struct Sygnal {
  uint32_t kolorPierwszejPolowy;
  uint32_t kolorDrugiejPolowy;
  bool pisk;

  bool operator==(const Sygnal& inny) const {
    return kolorPierwszejPolowy == inny.kolorPierwszejPolowy &&
           kolorDrugiejPolowy == inny.kolorDrugiejPolowy && pisk == inny.pisk;
  }
};

static Sygnal ostatniSygnal = {ZGASZONY, ZGASZONY, false};
static bool poprzednioDotarlo = false;
static unsigned long chwilaPotwierdzenia = 0;

static Tryb aktualnyTryb() {
  if (wezwanie == WEZWANIE_SOS) return Tryb::Sos;
  if (szukanie) return Tryb::Szukanie;
  if (wezwanie == WEZWANIE_LEKARZ && kolor == 'K') return Tryb::Wezwanie;
  if (kolor == 'K') return Tryb::Kolor;
  if (kodAlarmu == 1 && !alarmWyciszony()) return Tryb::Alarm;
  if (wezwanie == WEZWANIE_LEKARZ) return Tryb::Wezwanie;
  if (kodAlarmu == 3 || stanTemp == 2) return Tryb::PoprawCzujnik;
  return Tryb::Kolor;
}

static uint32_t kolorSegregacji() {
  switch (kolor) {
    case 'G': return ZIELONY_SLABY;
    case 'Y': return ZOLTY_SLABY;
    case 'R': return CZERWONY_SLABY;
    case 'K': return FIOLETOWY_SLABY;
    default: return ZGASZONY;
  }
}

static Sygnal sygnalSzukania(unsigned long teraz) {
  bool pierwszaFaza = teraz % SZUKANIE_OKRES_MS < SZUKANIE_PISK_MS;
  return pierwszaFaza ? Sygnal{CZERWONY_MOCNY, NIEBIESKI_MOCNY, true}
                      : Sygnal{NIEBIESKI_MOCNY, CZERWONY_MOCNY, false};
}

static Sygnal sygnalAlarmu(unsigned long teraz) {
  unsigned long faza = teraz % ALARM_OKRES_MS;
  bool wlaczony = faza < ALARM_SERIA_MS && faza % ALARM_TAKT_MS < ALARM_PISK_MS;
  uint32_t kolorDiod = wlaczony ? CZERWONY_MOCNY : ZGASZONY;
  return {kolorDiod, kolorDiod, wlaczony};
}

static Sygnal sygnalPoprawCzujnik(unsigned long teraz) {
  bool pisk = teraz % CZUJNIK_OKRES_MS < CZUJNIK_PISK_MS && !alarmWyciszony();
  uint32_t kolorDiod = teraz % (2 * CZUJNIK_MIGANIE_MS) < CZUJNIK_MIGANIE_MS ? NIEBIESKI_SLABY : ZGASZONY;
  return {kolorDiod, kolorDiod, pisk};
}

static Sygnal sygnalSos(unsigned long teraz) {
  if (wezwanieDotarlo) {
    bool pierwszaFaza = teraz % (2 * SOS_PO_ACK_TAKT_MS) < SOS_PO_ACK_TAKT_MS;
    bool pisk = teraz % SOS_PO_ACK_OKRES_MS < SOS_PO_ACK_PISK_MS;
    return pierwszaFaza ? Sygnal{CZERWONY_MOCNY, BIALY_MOCNY, pisk} : Sygnal{BIALY_MOCNY, CZERWONY_MOCNY, pisk};
  }
  bool pierwszaFaza = teraz % (2 * SOS_TAKT_MS) < SOS_TAKT_MS;
  unsigned long faza = teraz % SOS_OKRES_MS;
  bool pisk = faza < SOS_SERIA_MS && pierwszaFaza;
  return pierwszaFaza ? Sygnal{CZERWONY_MOCNY, BIALY_MOCNY, pisk} : Sygnal{BIALY_MOCNY, CZERWONY_MOCNY, pisk};
}

static Sygnal sygnalWezwania(unsigned long teraz) {
  if (wezwanieDotarlo) {
    uint32_t kolorDiod = teraz % (2 * WEZWANIE_PO_ACK_TAKT_MS) < WEZWANIE_PO_ACK_TAKT_MS ? ZOLTY_MOCNY : ZOLTY_SLABY;
    return {kolorDiod, kolorDiod, false};
  }
  uint32_t kolorDiod = teraz % (2 * WEZWANIE_TAKT_MS) < WEZWANIE_TAKT_MS ? ZOLTY_MOCNY : ZGASZONY;
  bool pisk = teraz % WEZWANIE_OKRES_MS < WEZWANIE_PISK_MS;
  return {kolorDiod, kolorDiod, pisk};
}

static bool piskPotwierdzenia(unsigned long teraz) {
  if (wezwanieDotarlo && !poprzednioDotarlo) chwilaPotwierdzenia = teraz;
  poprzednioDotarlo = wezwanieDotarlo;
  if (chwilaPotwierdzenia == 0) return false;
  unsigned long minelo = teraz - chwilaPotwierdzenia;
  if (minelo >= POTWIERDZENIE_MS) {
    chwilaPotwierdzenia = 0;
    return false;
  }
  return minelo % POTWIERDZENIE_PRZERWA_MS < POTWIERDZENIE_PISK_MS;
}

static Sygnal sygnalTrybu() {
  unsigned long teraz = millis();
  switch (aktualnyTryb()) {
    case Tryb::Sos: return sygnalSos(teraz);
    case Tryb::Wezwanie: return sygnalWezwania(teraz);
    case Tryb::Szukanie: return sygnalSzukania(teraz);
    case Tryb::Alarm: return sygnalAlarmu(teraz);
    case Tryb::PoprawCzujnik: return sygnalPoprawCzujnik(teraz);
    default: return {kolorSegregacji(), kolorSegregacji(), false};
  }
}

static Sygnal aktualnySygnal() {
  Sygnal sygnal = sygnalTrybu();
  if (piskPotwierdzenia(millis())) sygnal.pisk = true;
  return sygnal;
}

static void ustaw(const Sygnal& sygnal) {
  for (int i = 0; i < LICZBA_DIOD; i++) {
    listwa.setPixelColor(i, i < LICZBA_DIOD / 2 ? sygnal.kolorPierwszejPolowy : sygnal.kolorDrugiejPolowy);
  }
  listwa.show();
  digitalWrite(PIN_BUZZER, sygnal.pisk ? BUZZER_WLACZ : BUZZER_WYLACZ);
  ostatniSygnal = sygnal;
}

void ledBuzzerStart() {
  digitalWrite(PIN_BUZZER, BUZZER_WYLACZ);
  pinMode(PIN_BUZZER, OUTPUT);
  listwa.begin();
  ustaw(ostatniSygnal);
}

void ledBuzzerObsluga() {
  Sygnal sygnal = aktualnySygnal();
  if (!(sygnal == ostatniSygnal)) {
    ustaw(sygnal);
  }
}
