#include "oled.h"
#include "strona.h"

#include <Wire.h>
#include <WiFi.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SH110X.h>

// ---------- Ustawienia ----------

static constexpr int PIN_SDA = 17;
static constexpr int PIN_SCL = 18;
static constexpr uint8_t ADRES_OLED = 0x3C;
static constexpr uint32_t PREDKOSC_I2C = 400000;      // krotkie kable, szybkie odswiezanie
static constexpr unsigned long ODSWIEZANIE_MS = 500;  // co tyle miga alarm
static constexpr int ZNAKI_W_LINII = 21;              // 128 px / 6 px na znak

static Adafruit_SH1106G ekran(128, 64, &Wire, -1);
static bool oledDziala = false;
static unsigned long ostatnieOdswiezenie = 0;
static bool migniecie = false;

// ---------- Pomocnicze ----------

// jedna linia tekstu, przycieta do szerokosci ekranu
static void linia(int y, const String& tekst, bool odwrocona) {
  if (odwrocona) {
    ekran.fillRect(0, y - 1, 128, 10, SH110X_WHITE);
    ekran.setTextColor(SH110X_BLACK);
  } else {
    ekran.setTextColor(SH110X_WHITE);
  }
  ekran.setCursor(1, y);
  ekran.print(tekst.substring(0, ZNAKI_W_LINII));
  ekran.setTextColor(SH110X_WHITE);
}

// "ALARM 7: P1 P2 P3 +4" - liczba, tyle numerow ile sie zmiesci, reszta jako "+N"
static String liniaZLista(const String& etykieta, const String& lista) {
  int ile = 1;
  for (unsigned int i = 0; i < lista.length(); i++) {
    if (lista[i] == ' ') ile++;
  }

  String tekst = etykieta + " " + String(ile) + ":";
  int pokazane = 0;
  int start = 0;
  while (start < (int)lista.length()) {
    int koniec = lista.indexOf(' ', start);
    if (koniec < 0) koniec = lista.length();
    String numer = lista.substring(start, koniec);
    bool ostatni = (pokazane == ile - 1);
    int miejsceNaReszte = ostatni ? 0 : 4;   // " +NN"
    if ((int)(tekst.length() + 1 + numer.length()) > ZNAKI_W_LINII - miejsceNaReszte) break;
    tekst += " " + numer;
    pokazane++;
    start = koniec + 1;
  }
  if (pokazane < ile) tekst += " +" + String(ile - pokazane);
  return tekst;
}

static void rysuj() {
  String alarmy = stronaAlarmy();
  String czujnik = stronaPoprawCzujnik();
  String cisza = stronaBrakSygnalu();

  ekran.clearDisplay();
  ekran.setTextSize(1);

  // naglowek: ile tabletow jest podlaczonych do Wi-Fi
  linia(0, "TRIAGE  tablety: " + String(WiFi.softAPgetStationNum()), false);

  // duza liczba pacjentow
  ekran.setTextSize(2);
  ekran.setCursor(1, 12);
  ekran.print("Pacjenci ");
  ekran.print(stronaLiczbaPacjentow());
  ekran.setTextSize(1);

  // alarmy: migajacy, odwrocony pasek
  if (alarmy.length() > 0) {
    linia(33, liniaZLista("ALARM", alarmy), migniecie);
  } else {
    linia(33, "Brak alarmow", false);
  }
  if (czujnik.length() > 0) linia(44, liniaZLista("Czujnik", czujnik), false);
  if (cisza.length() > 0) linia(55, liniaZLista("Brak sygn", cisza), false);

  ekran.display();
}

// ---------- Start i petla ----------

void oledSetup() {
  Wire.begin(PIN_SDA, PIN_SCL);
  Wire.setClock(PREDKOSC_I2C);
  oledDziala = ekran.begin(ADRES_OLED, true);
  if (!oledDziala) {
    Serial.println("[oled] brak ekranu pod 0x3C - bramka dziala dalej bez OLED-a");
    return;
  }
  ekran.setTextWrap(false);
  Serial.println("[oled] ekran gotowy");
  rysuj();
}

void oledObsluga() {
  if (!oledDziala) return;
  if (millis() - ostatnieOdswiezenie < ODSWIEZANIE_MS) return;
  ostatnieOdswiezenie = millis();
  migniecie = !migniecie;
  rysuj();
}
