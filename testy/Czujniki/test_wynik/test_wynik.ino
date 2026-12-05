#include <Arduino.h>

constexpr int BRAK_ODCZYTU = -1;

constexpr int STAN_TEMP_POMIAR = 0;
constexpr int STAN_TEMP_OK = 1;
constexpr int STAN_TEMP_POPRAW = 2;

constexpr int ALARM_BRAK = 0;
constexpr int ALARM_POGORSZENIE = 1;
constexpr int ALARM_POPRAW_CZUJNIK = 3;

constexpr int PUNKTY_KRYTYCZNE = 3;
constexpr int PROG_SUMY_ALARMU = 5;
constexpr int WZROST_WYNIKU_PRZERYWAJACY_WYCISZENIE = 2;
constexpr int SPADEK_SPO2_ALARMU = 5;

constexpr char KOLOR_CZARNY = 'K';

struct Pomiar {
  int tetno;
  int spo2;
  float temperatura;
  int stanTemp;
  bool palec;
};

struct Punkty {
  int spo2;
  int tetno;
  int temperatura;
};

struct Wyciszenie {
  bool aktywne;
  int wynikPrzy;
  Punkty punktyPrzy;
};

struct Ocena {
  int wynik;
  int kodAlarmu;
};

int punktySpo2(int spo2) {
  if (spo2 == BRAK_ODCZYTU) return 0;
  if (spo2 <= 91) return 3;
  if (spo2 <= 93) return 2;
  if (spo2 <= 95) return 1;
  return 0;
}

int punktyTetna(int tetno) {
  if (tetno == BRAK_ODCZYTU) return 0;
  if (tetno <= 40) return 3;
  if (tetno <= 50) return 1;
  if (tetno <= 90) return 0;
  if (tetno <= 110) return 1;
  if (tetno <= 130) return 2;
  return 3;
}

int punktyTemperatury(float temperatura) {
  if (isnan(temperatura)) return 0;
  if (temperatura <= 35.0) return 3;
  if (temperatura <= 36.0) return 1;
  if (temperatura <= 38.0) return 0;
  if (temperatura <= 39.0) return 1;
  return 2;
}

bool temperaturaLiczySie(const Pomiar &p) {
  return p.stanTemp == STAN_TEMP_OK && !isnan(p.temperatura);
}

Punkty policzPunkty(const Pomiar &p) {
  Punkty punkty;
  punkty.spo2 = punktySpo2(p.spo2);
  punkty.tetno = punktyTetna(p.tetno);
  punkty.temperatura = temperaturaLiczySie(p) ? punktyTemperatury(p.temperatura) : 0;
  return punkty;
}

int policzWynik(const Pomiar &p, const Punkty &punkty) {
  bool jestCokolwiek = p.tetno != BRAK_ODCZYTU || p.spo2 != BRAK_ODCZYTU || temperaturaLiczySie(p);
  if (!jestCokolwiek) return BRAK_ODCZYTU;
  return punkty.spo2 + punkty.tetno + punkty.temperatura;
}

bool maPunktyKrytyczne(const Punkty &punkty) {
  return punkty.spo2 == PUNKTY_KRYTYCZNE || punkty.tetno == PUNKTY_KRYTYCZNE ||
         punkty.temperatura == PUNKTY_KRYTYCZNE;
}

bool czySpadekSpo2(int najwyzszeSpo2ZOkna, int spo2) {
  if (najwyzszeSpo2ZOkna == BRAK_ODCZYTU || spo2 == BRAK_ODCZYTU) return false;
  return najwyzszeSpo2ZOkna - spo2 >= SPADEK_SPO2_ALARMU;
}

bool nowoKrytyczny(int teraz, int przyWyciszeniu) {
  return teraz == PUNKTY_KRYTYCZNE && przyWyciszeniu < PUNKTY_KRYTYCZNE;
}

bool czyPrzerwacWyciszenie(const Wyciszenie &w, int wynik, const Punkty &punkty) {
  if (wynik != BRAK_ODCZYTU && w.wynikPrzy != BRAK_ODCZYTU &&
      wynik >= w.wynikPrzy + WZROST_WYNIKU_PRZERYWAJACY_WYCISZENIE) {
    return true;
  }
  return nowoKrytyczny(punkty.spo2, w.punktyPrzy.spo2) ||
         nowoKrytyczny(punkty.tetno, w.punktyPrzy.tetno) ||
         nowoKrytyczny(punkty.temperatura, w.punktyPrzy.temperatura);
}

Ocena ocen(const Pomiar &p, const Punkty &punkty, char kolor, bool spadekSpo2) {
  Ocena ocena;
  ocena.wynik = policzWynik(p, punkty);
  ocena.kodAlarmu = ALARM_BRAK;

  if (kolor == KOLOR_CZARNY) return ocena;

  bool pogorszenie = ocena.wynik >= PROG_SUMY_ALARMU || maPunktyKrytyczne(punkty) || spadekSpo2;
  if (pogorszenie) {
    ocena.kodAlarmu = ALARM_POGORSZENIE;
  } else if (!p.palec || p.stanTemp == STAN_TEMP_POPRAW) {
    ocena.kodAlarmu = ALARM_POPRAW_CZUJNIK;
  }
  return ocena;
}

int zaliczone = 0;
int niezaliczone = 0;

void sprawdz(const char *opis, int otrzymane, int oczekiwane) {
  if (otrzymane == oczekiwane) {
    zaliczone++;
    Serial.printf("  OK    %s = %d\n", opis, otrzymane);
  } else {
    niezaliczone++;
    Serial.printf("  BLAD  %s = %d, a powinno byc %d\n", opis, otrzymane, oczekiwane);
  }
}

Pomiar pomiar(int tetno, int spo2, float temperatura) {
  return Pomiar{tetno, spo2, temperatura, STAN_TEMP_OK, true};
}

Wyciszenie wyciszenieOd(const Pomiar &p) {
  Punkty punkty = policzPunkty(p);
  return Wyciszenie{true, policzWynik(p, punkty), punkty};
}

void sprawdzOcene(const char *opis, const Pomiar &p, char kolor, bool spadekSpo2, int oczekiwanyWynik,
                  int oczekiwanyAlarm) {
  Ocena ocena = ocen(p, policzPunkty(p), kolor, spadekSpo2);
  Serial.println(opis);
  sprawdz("wynik", ocena.wynik, oczekiwanyWynik);
  sprawdz("kodAlarmu", ocena.kodAlarmu, oczekiwanyAlarm);
}

void sprawdzWyciszenie(const char *opis, const Pomiar &p, const Wyciszenie &w, int oczekiwanyAlarm,
                       bool oczekiwanePrzerwanie) {
  Punkty punkty = policzPunkty(p);
  Ocena ocena = ocen(p, punkty, 'Y', false);
  Serial.println(opis);
  sprawdz("kodAlarmu (zostaje mimo wyciszenia)", ocena.kodAlarmu, oczekiwanyAlarm);
  sprawdz("koniec wyciszenia", czyPrzerwacWyciszenie(w, ocena.wynik, punkty), oczekiwanePrzerwanie);
}

void testGranicSpo2() {
  Serial.println("Granice SpO2:");
  sprawdz("SpO2 91", punktySpo2(91), 3);
  sprawdz("SpO2 92", punktySpo2(92), 2);
  sprawdz("SpO2 93", punktySpo2(93), 2);
  sprawdz("SpO2 94", punktySpo2(94), 1);
  sprawdz("SpO2 95", punktySpo2(95), 1);
  sprawdz("SpO2 96", punktySpo2(96), 0);
  sprawdz("SpO2 brak", punktySpo2(BRAK_ODCZYTU), 0);
}

void testGranicTetna() {
  Serial.println("Granice tetna:");
  sprawdz("tetno 40", punktyTetna(40), 3);
  sprawdz("tetno 41", punktyTetna(41), 1);
  sprawdz("tetno 50", punktyTetna(50), 1);
  sprawdz("tetno 51", punktyTetna(51), 0);
  sprawdz("tetno 90", punktyTetna(90), 0);
  sprawdz("tetno 91", punktyTetna(91), 1);
  sprawdz("tetno 110", punktyTetna(110), 1);
  sprawdz("tetno 111", punktyTetna(111), 2);
  sprawdz("tetno 130", punktyTetna(130), 2);
  sprawdz("tetno 131", punktyTetna(131), 3);
  sprawdz("tetno brak", punktyTetna(BRAK_ODCZYTU), 0);
}

void testGranicTemperatury() {
  Serial.println("Granice temperatury:");
  sprawdz("temp 35.0", punktyTemperatury(35.0), 3);
  sprawdz("temp 35.1", punktyTemperatury(35.1), 1);
  sprawdz("temp 36.0", punktyTemperatury(36.0), 1);
  sprawdz("temp 36.1", punktyTemperatury(36.1), 0);
  sprawdz("temp 38.0", punktyTemperatury(38.0), 0);
  sprawdz("temp 38.1", punktyTemperatury(38.1), 1);
  sprawdz("temp 39.0", punktyTemperatury(39.0), 1);
  sprawdz("temp 39.1", punktyTemperatury(39.1), 2);
  sprawdz("temp brak", punktyTemperatury(NAN), 0);
}

void testOcen() {
  sprawdzOcene("Zdrowy 75 / 98 / 36.6:", pomiar(75, 98, 36.6), 'Y', false, 0, ALARM_BRAK);
  sprawdzOcene("Lekko podwyzszone 100 / 95 / 36.6:", pomiar(100, 95, 36.6), 'Y', false, 2, ALARM_BRAK);
  sprawdzOcene("Suma 4, bez alarmu 115 / 93 / 36.6:", pomiar(115, 93, 36.6), 'Y', false, 4, ALARM_BRAK);
  sprawdzOcene("Suma 5 = alarm 115 / 93 / 38.5:", pomiar(115, 93, 38.5), 'Y', false, 5, ALARM_POGORSZENIE);
  sprawdzOcene("SpO2 90 = 3 pkt = alarm:", pomiar(75, 90, 36.6), 'Y', false, 3, ALARM_POGORSZENIE);
  sprawdzOcene("Tetno 135 = 3 pkt = alarm:", pomiar(135, 98, 36.6), 'Y', false, 3, ALARM_POGORSZENIE);
  sprawdzOcene("Temp 34.8 = 3 pkt = alarm:", pomiar(75, 98, 34.8), 'Y', false, 3, ALARM_POGORSZENIE);
  sprawdzOcene("Goraczka 39.5 = 2 pkt, bez alarmu:", pomiar(75, 98, 39.5), 'Y', false, 2, ALARM_BRAK);

  Pomiar temperaturaWPomiarze = pomiar(75, 98, 33.0);
  temperaturaWPomiarze.stanTemp = STAN_TEMP_POMIAR;
  sprawdzOcene("Temp jeszcze sie ustala (33.0 nie liczy sie):", temperaturaWPomiarze, 'Y', false, 0, ALARM_BRAK);

  Pomiar czujnikTempWypadl = pomiar(75, 98, 25.0);
  czujnikTempWypadl.stanTemp = STAN_TEMP_POPRAW;
  sprawdzOcene("Czujnik temp. wypadl spod pachy:", czujnikTempWypadl, 'Y', false, 0, ALARM_POPRAW_CZUJNIK);

  Pomiar bezPalca = Pomiar{BRAK_ODCZYTU, BRAK_ODCZYTU, 36.6, STAN_TEMP_OK, false};
  sprawdzOcene("Klips zsuniety, temp OK:", bezPalca, 'Y', false, 0, ALARM_POPRAW_CZUJNIK);

  Pomiar nicNieMa = Pomiar{BRAK_ODCZYTU, BRAK_ODCZYTU, NAN, STAN_TEMP_POMIAR, false};
  sprawdzOcene("Klips zsuniety, temp w pomiarze:", nicNieMa, 'Y', false, BRAK_ODCZYTU, ALARM_POPRAW_CZUJNIK);

  Pomiar bezPalcaHipotermia = Pomiar{BRAK_ODCZYTU, BRAK_ODCZYTU, 34.5, STAN_TEMP_OK, false};
  sprawdzOcene("Klips zsuniety, ale hipotermia (alarm wygrywa):", bezPalcaHipotermia, 'Y', false, 3, ALARM_POGORSZENIE);

  sprawdzOcene("Kolor czarny, SpO2 88 (bez alarmu):", pomiar(75, 88, 36.6), 'K', false, 3, ALARM_BRAK);
  sprawdzOcene("Kolor nienadany '-', SpO2 88:", pomiar(75, 88, 36.6), '-', false, 3, ALARM_POGORSZENIE);
}

void testTrenduSpo2() {
  Serial.println("Trend SpO2:");
  sprawdz("98 -> 93 to spadek", czySpadekSpo2(98, 93), true);
  sprawdz("98 -> 94 to nie spadek", czySpadekSpo2(98, 94), false);
  sprawdz("brak historii", czySpadekSpo2(BRAK_ODCZYTU, 90), false);

  sprawdzOcene("Spadek 98 -> 93 daje alarm mimo wyniku 2:", pomiar(75, 93, 36.6), 'Y', true, 2,
               ALARM_POGORSZENIE);
}

void testWyciszenia() {
  Wyciszenie przyAlarmie = wyciszenieOd(pomiar(115, 93, 38.5));
  sprawdzWyciszenie("Wyciszony, stan bez zmian (wynik 5):", pomiar(115, 93, 38.5), przyAlarmie, ALARM_POGORSZENIE,
                    false);
  sprawdzWyciszenie("Wyciszony, wynik +1 (5 -> 6):", pomiar(115, 93, 39.5), przyAlarmie, ALARM_POGORSZENIE, false);
  sprawdzWyciszenie("Wyciszony, SpO2 nowo 3 pkt (91):", pomiar(115, 91, 38.5), przyAlarmie, ALARM_POGORSZENIE, true);

  Wyciszenie przyWyniku3 = wyciszenieOd(pomiar(105, 95, 38.5));
  sprawdzWyciszenie("Wyciszony przy 3, teraz 5 (+2):", pomiar(115, 93, 38.5), przyWyniku3, ALARM_POGORSZENIE, true);

  Wyciszenie przySpo2Krytycznym = wyciszenieOd(pomiar(75, 90, 36.6));
  sprawdzWyciszenie("Wyciszony przy SpO2 90, dalej 90:", pomiar(75, 90, 36.6), przySpo2Krytycznym, ALARM_POGORSZENIE,
                    false);

  sprawdzWyciszenie("Wyciszony, klips zsuniety:", Pomiar{BRAK_ODCZYTU, BRAK_ODCZYTU, 36.6, STAN_TEMP_OK, false},
                    przyAlarmie, ALARM_POPRAW_CZUJNIK, false);
}

void setup() {
  Serial.begin(115200);
  delay(2000);
  Serial.println();
  Serial.println("=== TEST WYNIKU RYZYKA I ALARMOW ===");

  testGranicSpo2();
  testGranicTetna();
  testGranicTemperatury();
  testOcen();
  testTrenduSpo2();
  testWyciszenia();

  Serial.println();
  Serial.printf("WYNIK: %d OK, %d BLEDOW\n", zaliczone, niezaliczone);
  Serial.println(niezaliczone == 0 ? "WSZYSTKO DZIALA" : "SA BLEDY, sprawdz linie z BLAD");
}

void loop() {
}
