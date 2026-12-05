#include "buzzer.h"
#include "strona.h"

#include <Arduino.h>

// ---------- Ustawienia ----------

static constexpr int PIN_BUZZER = 4;
static constexpr int STAN_WLACZONY = HIGH;          // jesli modul piszczy na odwrot, zmien na LOW
static constexpr int STAN_WYLACZONY = (STAN_WLACZONY == HIGH) ? LOW : HIGH;

static constexpr unsigned long PISK_STARTU_MS = 150;
static constexpr unsigned long SPRAWDZANIE_STANU_MS = 200;   // co tyle pytamy strone o alarmy

// alarm: pisk 200 ms, przerwa 200 ms, pisk 200 ms, cisza do konca okresu 1,6 s
static constexpr unsigned long OKRES_ALARMU_MS = 1600;
static constexpr unsigned long DLUGOSC_PISKU_MS = 200;

// popraw czujnik: krotki pisk 60 ms co 5 s
static constexpr unsigned long OKRES_CZUJNIKA_MS = 5000;
static constexpr unsigned long PISK_CZUJNIKA_MS = 60;

// ---------- Stan ----------

static unsigned long koniecPiskuStartu = 0;
static unsigned long ostatnieSprawdzenie = 0;
static bool jestAlarm = false;
static bool jestZlyCzujnik = false;
static bool wlaczony = false;

static void ustaw(bool wlacz) {
  if (wlacz == wlaczony) return;   // nie piszemy na pin bez potrzeby
  wlaczony = wlacz;
  digitalWrite(PIN_BUZZER, wlacz ? STAN_WLACZONY : STAN_WYLACZONY);
}

static bool czyPiszczecAlarm(unsigned long teraz) {
  unsigned long faza = teraz % OKRES_ALARMU_MS;
  return faza < DLUGOSC_PISKU_MS
      || (faza >= 2 * DLUGOSC_PISKU_MS && faza < 3 * DLUGOSC_PISKU_MS);
}

static bool czyPiszczecCzujnik(unsigned long teraz) {
  return teraz % OKRES_CZUJNIKA_MS < PISK_CZUJNIKA_MS;
}

// ---------- Start i petla ----------

void buzzerSetup() {
  pinMode(PIN_BUZZER, OUTPUT);
  digitalWrite(PIN_BUZZER, STAN_WYLACZONY);
  koniecPiskuStartu = millis() + PISK_STARTU_MS;   // krotki pisk = buzzer dziala
  Serial.println("[buzzer] gotowy na GPIO4");
}

void buzzerObsluga() {
  unsigned long teraz = millis();

  if (teraz < koniecPiskuStartu) {
    ustaw(true);
    return;
  }

  // listy pacjentow skladamy rzadko, nie w kazdym obrocie petli
  if (teraz - ostatnieSprawdzenie >= SPRAWDZANIE_STANU_MS) {
    ostatnieSprawdzenie = teraz;
    jestAlarm = stronaAlarmy().length() > 0;
    jestZlyCzujnik = stronaPoprawCzujnik().length() > 0;
  }

  if (jestAlarm) {
    ustaw(czyPiszczecAlarm(teraz));
  } else if (jestZlyCzujnik) {
    ustaw(czyPiszczecCzujnik(teraz));
  } else {
    ustaw(false);
  }
}
