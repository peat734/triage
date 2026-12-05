#include "ekran.h"

#include <Fonts/FreeSans9pt7b.h>
#include <Fonts/FreeSansBold9pt7b.h>
#include <Fonts/FreeSansBold12pt7b.h>
#include <Fonts/FreeSansBold18pt7b.h>
#include <GxEPD2_BW.h>

#include "wspolne.h"

using Sterownik = GxEPD2_290_T94_V2;

static GxEPD2_BW<Sterownik, Sterownik::HEIGHT> ekran(
    Sterownik(PIN_EPAPIER_CS, PIN_EPAPIER_DC, PIN_EPAPIER_RST, PIN_EPAPIER_BUSY));

static constexpr unsigned long ODSWIEZANIE_MS = 3UL * 60UL * 1000UL;
static constexpr unsigned long MIN_ODSTEP_MS = 5000;

struct StanEkranu {
  char kolor;
  String imie;
  int kodAlarmu;
  int stanTemp;
  bool szukanie;
  String sprawdzil;

  bool operator==(const StanEkranu& inny) const {
    return kolor == inny.kolor && imie == inny.imie && kodAlarmu == inny.kodAlarmu &&
           stanTemp == inny.stanTemp && szukanie == inny.szukanie && sprawdzil == inny.sprawdzil;
  }
};

static StanEkranu narysowany;
static unsigned long ostatnieRysowanie = 0;

static StanEkranu aktualnyStan() {
  return {kolor, imie, kodAlarmu, stanTemp, szukanie, sprawdzil};
}

static const char* nazwaKoloru(char k) {
  switch (k) {
    case 'G': return "ZIELONY";
    case 'Y': return "ZOLTY";
    case 'R': return "CZERWONY";
    case 'K': return "CZARNY";
    default: return "BEZ KOLORU";
  }
}

static const char* opisStanu() {
  if (szukanie) return "SZUKANY PRZEZ LEKARZA";
  if (kodAlarmu == 1) return "ALARM: SPRAWDZ";
  if (kodAlarmu == 3) return "POPRAW CZUJNIK";
  if (stanTemp == 2) return "POPRAW CZUJNIK TEMP.";
  if (stanTemp == 0) return "POMIAR...";
  return "stabilny";
}

static String liczbaLubBrak(int wartosc, const char* jednostka) {
  return wartosc < 0 ? String("--") : String(wartosc) + jednostka;
}

static String tekstTemperatury() {
  if (stanTemp != 1 || isnan(temperatura)) {
    return "--.-C";
  }
  return String(temperatura, 1) + "C";
}

static void pisz(const GFXfont* czcionka, int16_t x, int16_t y, const String& tekst) {
  ekran.setFont(czcionka);
  ekran.setCursor(x, y);
  ekran.print(tekst);
}

static void piszNaSrodku(const GFXfont* czcionka, int16_t y, const String& tekst) {
  int16_t x1, y1;
  uint16_t szerokosc, wysokosc;
  ekran.setFont(czcionka);
  ekran.getTextBounds(tekst, 0, y, &x1, &y1, &szerokosc, &wysokosc);
  ekran.setCursor((ekran.width() - szerokosc) / 2 - x1, y);
  ekran.print(tekst);
}

static void rysujKarte() {
  ekran.fillScreen(GxEPD_WHITE);
  ekran.setTextColor(GxEPD_BLACK);
  pisz(&FreeSansBold12pt7b, 4, 20, String(ID_ZAWIESZKI) + "  " + (imie.length() ? imie : String("NN")));

  ekran.fillRect(0, 28, ekran.width(), 34, GxEPD_BLACK);
  ekran.setTextColor(GxEPD_WHITE);
  piszNaSrodku(&FreeSansBold18pt7b, 55, nazwaKoloru(kolor));
  ekran.setTextColor(GxEPD_BLACK);

  if (kolor == 'K') {
    return;
  }

  pisz(&FreeSansBold12pt7b, 4, 86, "HR " + liczbaLubBrak(tetno, ""));
  pisz(&FreeSansBold12pt7b, 94, 86, "SpO2 " + liczbaLubBrak(spo2, "%"));
  pisz(&FreeSansBold12pt7b, 230, 86, tekstTemperatury());
  pisz(&FreeSansBold9pt7b, 4, 106, opisStanu());
  pisz(&FreeSans9pt7b, 4, 124,
       "Wynik: " + liczbaLubBrak(wynik, "") + "   Sprawdzony: " + (sprawdzil.length() ? sprawdzil : String("-")));
}

static void odswiez(bool pelne) {
  if (pelne) {
    ekran.setFullWindow();
  } else {
    ekran.setPartialWindow(0, 0, ekran.width(), ekran.height());
  }
  ekran.firstPage();
  do {
    rysujKarte();
  } while (ekran.nextPage());
  ekran.powerOff();
  narysowany = aktualnyStan();
  ostatnieRysowanie = millis();
}

void ekranStart() {
  ekran.init(115200, true, 2, false);
  ekran.setRotation(1);
  odswiez(true);
}

void ekranObsluga() {
  unsigned long odOstatniego = millis() - ostatnieRysowanie;
  if (odOstatniego >= ODSWIEZANIE_MS) {
    odswiez(true);
  } else if (odOstatniego >= MIN_ODSTEP_MS && !(aktualnyStan() == narysowany)) {
    odswiez(false);
  }
}
