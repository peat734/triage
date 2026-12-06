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
static constexpr int KOD_WEZWANIE = 4;
static constexpr int KOD_SOS = 5;

// przyciski: jedna nozka do pinu, druga do GND (wewnetrzny pull-up)
static constexpr int PIN_PRZYCISK_GORA = 16;
static constexpr int PIN_PRZYCISK_DOL = 15;
static constexpr int PIN_PRZYCISK_START = 14;
static constexpr unsigned long DRGANIA_STYKOW_MS = 40;
static constexpr unsigned long POWROT_DO_STARTU_MS = 30000;  // bez klikniec wracamy do ekranu startowego

static Adafruit_SH1106G ekran(128, 64, &Wire, -1);
static bool oledDziala = false;
static unsigned long ostatnieOdswiezenie = 0;
static bool migniecie = false;

// ---------- Ekrany ----------

// pozycja -1 = ekran startowy, 0..n-1 = pacjent w kolejnosci jak na tablecie
static String wybranyId = "";          // pamietamy pacjenta po numerze, nie po pozycji,
static unsigned long ostatnieKlikniecie = 0;  // zeby ekran nie skakal, gdy zmieni sie kolejnosc

// ---------- Przyciski ----------

struct Przycisk {
  int pin;
  bool wcisniety;
  unsigned long ostatniaZmiana;
};

static Przycisk przyciskGora = {PIN_PRZYCISK_GORA, false, 0};
static Przycisk przyciskDol = {PIN_PRZYCISK_DOL, false, 0};
static Przycisk przyciskStart = {PIN_PRZYCISK_START, false, 0};

// true tylko raz, w chwili wcisniecia (drgania stykow odfiltrowane)
static bool kliknieto(Przycisk& p) {
  bool terazWcisniety = digitalRead(p.pin) == LOW;
  if (terazWcisniety == p.wcisniety) return false;
  if (millis() - p.ostatniaZmiana < DRGANIA_STYKOW_MS) return false;
  p.ostatniaZmiana = millis();
  p.wcisniety = terazWcisniety;
  Serial.printf("[oled] przycisk GPIO%d %s\n", p.pin, terazWcisniety ? "wcisniety" : "puszczony");
  return terazWcisniety;
}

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

// tekst przy prawej krawedzi ekranu
static void tekstZPrawej(int y, const String& tekst) {
  ekran.setCursor(128 - tekst.length() * 6, y);
  ekran.print(tekst);
}

// czcionka OLED-a nie ma polskich liter: "Łódź" -> "Lodz"
static String bezOgonkow(String tekst) {
  const char* zamiany[][2] = {
    {"ą", "a"}, {"ć", "c"}, {"ę", "e"}, {"ł", "l"}, {"ń", "n"}, {"ó", "o"}, {"ś", "s"}, {"ź", "z"}, {"ż", "z"},
    {"Ą", "A"}, {"Ć", "C"}, {"Ę", "E"}, {"Ł", "L"}, {"Ń", "N"}, {"Ó", "O"}, {"Ś", "S"}, {"Ź", "Z"}, {"Ż", "Z"},
  };
  for (auto& z : zamiany) tekst.replace(z[0], z[1]);
  return tekst;
}

static String liczbaLubKreska(int wartosc, const char* jednostka) {
  if (wartosc < 0) return "-";
  return String(wartosc) + jednostka;
}

static String czasTemu(unsigned long sekundy) {
  if (sekundy < 60) return String(sekundy) + "s";
  return String(sekundy / 60) + "min";
}

static String nazwaKoloru(char kolor) {
  switch (kolor) {
    case 'G': return "ZIELONY";
    case 'Y': return "ZOLTY";
    case 'R': return "CZERWONY";
    case 'K': return "CZARNY";
    default:  return "BEZ KOLORU";
  }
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

// na ktorej pozycji jest teraz wybrany pacjent; -1 = ekran startowy (albo pacjent zniknal)
static int pozycjaWybranego() {
  if (wybranyId.length() == 0) return -1;
  PacjentWidok p;
  for (int i = 0; stronaPacjentWgPilnosci(i, p); i++) {
    if (p.id == wybranyId) return i;
  }
  return -1;
}

static void wybierzPozycje(int pozycja) {
  PacjentWidok p;
  if (pozycja >= 0 && stronaPacjentWgPilnosci(pozycja, p)) {
    wybranyId = p.id;
  } else {
    wybranyId = "";   // ekran startowy
  }
}

// ---------- Rysowanie ----------

static void rysujStart() {
  String alarmy = stronaAlarmy();
  String czujnik = stronaPoprawCzujnik();
  String cisza = stronaBrakSygnalu();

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
}

static void rysujPacjenta(int pozycja) {
  PacjentWidok p;
  if (!stronaPacjentWgPilnosci(pozycja, p)) return;

  // naglowek: numer, pozycja na liscie, a z prawej miga "ALARM!", jesli ktokolwiek ma alarm
  linia(0, p.id + "  " + String(pozycja + 1) + "/" + String(stronaLiczbaPacjentow()), false);
  if (migniecie && stronaAlarmy().length() > 0) tekstZPrawej(0, "ALARM!");

  linia(11, bezOgonkow(p.imie) + (p.miejsce.length() > 0 ? ", " + bezOgonkow(p.miejsce) : ""), false);

  // kolor na czarnym pasku jak na e-papierze, przy alarmie pasek miga
  String stan = "";
  if (p.brakSygnalu) stan = " BRAK SYGN";
  else if (p.kodAlarmu == KOD_SOS) stan = " SOS";
  else if (p.kodAlarmu == KOD_WEZWANIE) stan = " WEZWANIE";
  else if (p.alarm) stan = " ALARM";
  else if (p.kodAlarmu == 3 && p.kolor != 'K') stan = " CZUJNIK";
  linia(22, nazwaKoloru(p.kolor) + stan, p.alarm ? migniecie : true);

  if (p.kolor == 'K') return;   // przy czarnym tylko numer, imie i kolor

  String temperatura = isnan(p.temperatura) ? String("-") : String(p.temperatura, 1) + "C";
  linia(33, "HR " + liczbaLubKreska(p.tetno, "") + "  SpO2 " + liczbaLubKreska(p.spo2, "%"), false);
  linia(43, "T " + temperatura + "  Wynik " + liczbaLubKreska(p.wynik, ""), false);

  String sprawdzony = p.sekundOdSprawdzenia < 0 ? String("niesprawdz.") : p.sprawdzil + " " + czasTemu(p.sekundOdSprawdzenia);
  linia(54, sprawdzony + "  syg " + czasTemu(p.sekundOdSygnalu), false);
}

static void rysuj() {
  ekran.clearDisplay();
  ekran.setTextSize(1);
  int pozycja = pozycjaWybranego();
  if (pozycja < 0) {
    wybranyId = "";
    rysujStart();
  } else {
    rysujPacjenta(pozycja);
  }
  ekran.display();
}

// ---------- Obsluga przyciskow ----------

// lista w kolko: start -> pacjent 1 -> ... -> pacjent n -> start
static bool obsluzPrzyciski() {
  bool dol = kliknieto(przyciskDol);
  bool gora = kliknieto(przyciskGora);
  bool start = kliknieto(przyciskStart);
  if (!dol && !gora && !start) return false;

  int pozycja = pozycjaWybranego();
  int liczba = stronaLiczbaPacjentow();

  if (start) {
    wybierzPozycje(-1);
  } else if (dol) {
    wybierzPozycje(pozycja + 1 < liczba ? pozycja + 1 : -1);
  } else if (pozycja < 0) {
    wybierzPozycje(liczba - 1);
  } else {
    wybierzPozycje(pozycja - 1);
  }

  ostatnieKlikniecie = millis();
  Serial.println(wybranyId.length() > 0 ? "[oled] pokazuje " + wybranyId : String("[oled] ekran startowy"));
  return true;
}

// ---------- Start i petla ----------

void oledSetup() {
  pinMode(PIN_PRZYCISK_GORA, INPUT_PULLUP);
  pinMode(PIN_PRZYCISK_DOL, INPUT_PULLUP);
  pinMode(PIN_PRZYCISK_START, INPUT_PULLUP);
  Serial.printf("[oled] przyciski (1 = puszczony, 0 = wcisniety lub zwarty do GND): GORA GPIO%d=%d  DOL GPIO%d=%d  START GPIO%d=%d\n",
                PIN_PRZYCISK_GORA, digitalRead(PIN_PRZYCISK_GORA),
                PIN_PRZYCISK_DOL, digitalRead(PIN_PRZYCISK_DOL),
                PIN_PRZYCISK_START, digitalRead(PIN_PRZYCISK_START));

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

  bool klikniecie = obsluzPrzyciski();

  // nikt nie klika od 30 s: wracamy do ekranu z alarmami wszystkich pacjentow
  if (wybranyId.length() > 0 && millis() - ostatnieKlikniecie > POWROT_DO_STARTU_MS) {
    wybranyId = "";
    klikniecie = true;
  }

  if (!klikniecie && millis() - ostatnieOdswiezenie < ODSWIEZANIE_MS) return;
  if (!klikniecie) migniecie = !migniecie;
  ostatnieOdswiezenie = millis();
  rysuj();
}
