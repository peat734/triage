#include "ekran.h"

#include <GxEPD2_BW.h>
#include <U8g2_for_Adafruit_GFX.h>

#include "nfc.h"
#include "wspolne.h"

using Sterownik = GxEPD2_290_T94_V2;

static GxEPD2_BW<Sterownik, Sterownik::HEIGHT> ekran(
    Sterownik(PIN_EPAPIER_CS, PIN_EPAPIER_DC, PIN_EPAPIER_RST, PIN_EPAPIER_BUSY));

static U8G2_FOR_ADAFRUIT_GFX czcionki;

static const uint8_t* const MALA = u8g2_font_helvR10_tf;
static const uint8_t* const MALA_GRUBA = u8g2_font_helvB10_tf;
static const uint8_t* const SREDNIA = u8g2_font_helvB14_tf;
static const uint8_t* const DUZA = u8g2_font_helvB24_tf;

static constexpr unsigned long ODSWIEZANIE_MS = 3UL * 60UL * 1000UL;
static constexpr unsigned long MIN_ODSTEP_MS = 5000;
static constexpr unsigned long MINUTA_MS = 60UL * 1000UL;
static constexpr unsigned long MINUT_W_GODZINIE = 60;
static constexpr int DZIELNIK_BATERII = 2;
static constexpr int BRAK_BATERII_MV = 2500;
static constexpr int BATERIA_PUSTA_MV = 3300;
static constexpr int BATERIA_PELNA_MV = 4200;

struct StanEkranu {
  char kolor;
  String imie;
  int kodAlarmu;
  int stanTemp;
  bool szukanie;
  String sprawdzil;
  int wezwanie;
  bool wezwanieDotarlo;

  bool operator==(const StanEkranu& inny) const {
    return kolor == inny.kolor && imie == inny.imie && kodAlarmu == inny.kodAlarmu &&
           stanTemp == inny.stanTemp && szukanie == inny.szukanie && sprawdzil == inny.sprawdzil &&
           wezwanie == inny.wezwanie && wezwanieDotarlo == inny.wezwanieDotarlo;
  }
};

static StanEkranu narysowany;
static unsigned long ostatnieRysowanie = 0;

static StanEkranu aktualnyStan() {
  return {kolor, imie, kodAlarmu, stanTemp, szukanie, sprawdzil, wezwanie, wezwanieDotarlo};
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
  if (wezwanie == WEZWANIE_SOS) return wezwanieDotarlo ? "SOS - LEKARZ POWIADOMIONY" : "SOS - WYSYLAM...";
  if (szukanie) return "SZUKANY PRZEZ LEKARZA";
  if (wezwanie == WEZWANIE_LEKARZ) return wezwanieDotarlo ? "LEKARZ POWIADOMIONY" : "WZYWAM LEKARZA...";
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

static String tekstSprawdzenia() {
  if (sprawdzil.length() == 0) {
    return "-";
  }
  if (nfcChwilaSprawdzenia() == 0) {
    return sprawdzil;
  }
  unsigned long minuty = (millis() - nfcChwilaSprawdzenia()) / MINUTA_MS;
  if (minuty == 0) {
    return sprawdzil + " teraz";
  }
  if (minuty < MINUT_W_GODZINIE) {
    return sprawdzil + " " + String(minuty) + " min";
  }
  return sprawdzil + " " + String(minuty / MINUT_W_GODZINIE) + " h";
}

int bateriaProcent() {
  int miliwolty = analogReadMilliVolts(PIN_BATERIA) * DZIELNIK_BATERII;
  if (miliwolty < BRAK_BATERII_MV) {
    return -1;
  }
  return constrain(map(miliwolty, BATERIA_PUSTA_MV, BATERIA_PELNA_MV, 0, 100), 0, 100);
}

static void kolorTekstu(uint16_t pierwszyPlan, uint16_t tlo) {
  czcionki.setForegroundColor(pierwszyPlan);
  czcionki.setBackgroundColor(tlo);
}

static void pisz(const uint8_t* czcionka, int16_t x, int16_t y, const String& tekst) {
  czcionki.setFont(czcionka);
  czcionki.setCursor(x, y);
  czcionki.print(tekst);
}

static int16_t szerokoscTekstu(const uint8_t* czcionka, const String& tekst) {
  czcionki.setFont(czcionka);
  return czcionki.getUTF8Width(tekst.c_str());
}

static void piszNaSrodku(const uint8_t* czcionka, int16_t y, const String& tekst) {
  pisz(czcionka, (ekran.width() - szerokoscTekstu(czcionka, tekst)) / 2, y, tekst);
}

static void piszDoPrawej(const uint8_t* czcionka, int16_t y, const String& tekst) {
  pisz(czcionka, ekran.width() - szerokoscTekstu(czcionka, tekst) - 4, y, tekst);
}

static void rysujKarte() {
  ekran.fillScreen(GxEPD_WHITE);
  kolorTekstu(GxEPD_BLACK, GxEPD_WHITE);
  pisz(SREDNIA, 4, 20, String(ID_ZAWIESZKI) + "  " + (imie.length() ? imie : String("NN")));
  int bateria = bateriaProcent();
  if (bateria >= 0) {
    piszDoPrawej(MALA, 18, String(bateria) + "%");
  }

  ekran.fillRect(0, 28, ekran.width(), 34, GxEPD_BLACK);
  kolorTekstu(GxEPD_WHITE, GxEPD_BLACK);
  piszNaSrodku(DUZA, 55, nazwaKoloru(kolor));
  kolorTekstu(GxEPD_BLACK, GxEPD_WHITE);

  if (kolor == 'K') {
    if (wezwanie != WEZWANIE_BRAK) pisz(MALA_GRUBA, 4, 106, opisStanu());
    return;
  }

  pisz(SREDNIA, 4, 86, "HR " + liczbaLubBrak(tetno, ""));
  pisz(SREDNIA, 94, 86, "SpO2 " + liczbaLubBrak(spo2, "%"));
  pisz(SREDNIA, 230, 86, tekstTemperatury());
  pisz(MALA_GRUBA, 4, 106, opisStanu());
  pisz(MALA, 4, 124, "Wynik: " + liczbaLubBrak(wynik, "") + "  Sprawdzony: " + tekstSprawdzenia());
}

static constexpr unsigned long MIN_CZAS_ODSWIEZENIA_MS = 300;
static bool ostrzezenieEkranu = false;

static void odswiez() {
  unsigned long start = millis();
  ekran.setFullWindow();
  narysowany = aktualnyStan();
  ekran.firstPage();
  do {
    rysujKarte();
  } while (ekran.nextPage());
  ekran.powerOff();
  ostatnieRysowanie = millis();
  if (ostatnieRysowanie - start < MIN_CZAS_ODSWIEZENIA_MS && !ostrzezenieEkranu) {
    ostrzezenieEkranu = true;
    Serial.println("[ekran] UWAGA: e-papier odswiezyl sie za szybko - nie odpowiada. Sprawdz BUSY->GPIO41, "
                   "RST->GPIO42, CS->GPIO10, DC->GPIO14, DIN->GPIO11, CLK->GPIO12, VCC->3V3, GND");
  }
}

void ekranStart() {
  ekran.init(115200, true, 2, false);
  ekran.setRotation(1);
  czcionki.begin(ekran);
  czcionki.setFontMode(1);
  czcionki.setFontDirection(0);
  odswiez();
}

void ekranObsluga() {
  unsigned long odOstatniego = millis() - ostatnieRysowanie;
  if (odOstatniego >= ODSWIEZANIE_MS || (odOstatniego >= MIN_ODSTEP_MS && !(aktualnyStan() == narysowany))) {
    odswiez();
  }
}
