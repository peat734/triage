#include "przyciski.h"

#include "wspolne.h"

static constexpr unsigned long DREBANIE_MS = 40;
static constexpr unsigned long CZAS_SOS_MS = 1000;
static constexpr unsigned long CZAS_ANULOWANIA_MS = 3000;

struct Przycisk {
  int pin;
  bool wcisniety;
  bool ostatniOdczyt;
  unsigned long zmianaOdczytu;
  unsigned long wcisnietyOd;
  bool obsluzony;
};

static Przycisk lekarz = {PIN_PRZYCISK_1, false, false, 0, 0, false};
static Przycisk sos = {PIN_PRZYCISK_2, false, false, 0, 0, false};

static void ustawWezwanie(int nowe, const char* opis) {
  if (wezwanie == nowe) return;
  wezwanie = nowe;
  wezwanieDotarlo = false;
  noweWezwanie = true;
  Serial.printf("[przyciski] %s\n", opis);
}

static void czytaj(Przycisk& p, unsigned long teraz) {
  bool odczyt = digitalRead(p.pin) == LOW;
  if (odczyt != p.ostatniOdczyt) {
    p.ostatniOdczyt = odczyt;
    p.zmianaOdczytu = teraz;
  }
  if (odczyt == p.wcisniety || teraz - p.zmianaOdczytu < DREBANIE_MS) return;
  p.wcisniety = odczyt;
  p.wcisnietyOd = teraz;
  p.obsluzony = false;
}

static void obsluzLekarza(unsigned long teraz) {
  if (!lekarz.wcisniety || lekarz.obsluzony) return;
  if (wezwanie != WEZWANIE_BRAK) {
    if (teraz - lekarz.wcisnietyOd >= CZAS_ANULOWANIA_MS) {
      lekarz.obsluzony = true;
      ustawWezwanie(WEZWANIE_BRAK, "wezwanie ANULOWANE przez pacjenta");
    }
    return;
  }
  lekarz.obsluzony = true;
  ustawWezwanie(WEZWANIE_LEKARZ, "PRZYCISK 1: wezwanie lekarza");
}

static void obsluzSos(unsigned long teraz) {
  if (!sos.wcisniety || sos.obsluzony) return;
  if (teraz - sos.wcisnietyOd < CZAS_SOS_MS) return;
  sos.obsluzony = true;
  ustawWezwanie(WEZWANIE_SOS, "PRZYCISK 2: SOS - pacjent w bardzo zlym stanie");
}

void przyciskiStart() {
  if (PIN_PRZYCISK_1 < 0 || PIN_PRZYCISK_2 < 0) return;
  pinMode(PIN_PRZYCISK_1, INPUT_PULLUP);
  pinMode(PIN_PRZYCISK_2, INPUT_PULLUP);
  unsigned long teraz = millis();
  for (Przycisk* p : {&lekarz, &sos}) {
    p->ostatniOdczyt = digitalRead(p->pin) == LOW;
    p->wcisniety = p->ostatniOdczyt;
    p->obsluzony = true;
    p->zmianaOdczytu = teraz;
  }
  Serial.printf("[przyciski] GPIO%d: %s, GPIO%d: %s\n", PIN_PRZYCISK_1,
                lekarz.wcisniety ? "WCISNIETY na starcie - zwarcie do GND?" : "OK", PIN_PRZYCISK_2,
                sos.wcisniety ? "WCISNIETY na starcie - zwarcie do GND?" : "OK");
}

void przyciskiObsluga() {
  if (PIN_PRZYCISK_1 < 0 || PIN_PRZYCISK_2 < 0) return;
  unsigned long teraz = millis();
  czytaj(lekarz, teraz);
  czytaj(sos, teraz);
  obsluzSos(teraz);
  obsluzLekarza(teraz);
}
