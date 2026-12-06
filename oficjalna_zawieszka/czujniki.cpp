#include "czujniki.h"

#include <SparkFun_TMP117.h>
#include <Wire.h>

#include "MAX30105.h"
#include "heartRate.h"
#include "spo2_algorithm.h"
#include "wspolne.h"

static constexpr uint32_t CZESTOTLIWOSC_I2C = 100000;
static constexpr uint8_t ADRESY_TMP117[] = {0x48, 0x49, 0x4A, 0x4B};
static constexpr uint8_t ADRES_MAX30102 = 0x57;

static constexpr byte JASNOSC_DIOD = 0x1F;
static constexpr byte USREDNIANIE_W_CZUJNIKU = 4;
static constexpr byte TRYB_DIOD_RED_IR = 2;
static constexpr int CZESTOTLIWOSC_PROBKOWANIA = 400;
static constexpr int SZEROKOSC_IMPULSU = 411;
static constexpr int ZAKRES_ADC = 4096;

static constexpr unsigned long OKRES_PROBKI_MS = 1000 / (CZESTOTLIWOSC_PROBKOWANIA / USREDNIANIE_W_CZUJNIKU);

static constexpr long PROG_PALCA_IR = 50000;
static constexpr unsigned long CZAS_USTALANIA_PALCA_MS = 2000;
static constexpr unsigned long MAKS_CISZA_CZUJNIKA_PULSU_MS = 1000;

static constexpr int MIN_TETNO = 30;
static constexpr int MAX_TETNO = 220;
static constexpr int LICZBA_UDEROW_DO_SREDNIEJ = 4;
static constexpr int MIN_UDEROW_DO_WYNIKU = 2;
static constexpr int MAKS_ODCHYLENIE_UDERZENIA_PROC = 40;
static constexpr int MAKS_ODRZUCONYCH_Z_RZEDU = 3;
static constexpr unsigned long MAKS_PRZERWA_MIEDZY_UDERZENIAMI_MS = 5000;

static constexpr int ROZMIAR_BUFORA_SPO2 = 100;
static constexpr int PRZESUNIECIE_BUFORA_SPO2 = 25;
static constexpr int PROBKI_NA_JEDNA_DO_SPO2 = 4;
static constexpr int LICZBA_WYNIKOW_SPO2 = 5;
static constexpr int MIN_SPO2 = 70;
static constexpr int MAX_SPO2 = 100;

static constexpr unsigned long OKRES_OCENY_MS = 1000;
static constexpr unsigned long OKRES_TEMPERATURY_MS = 5000;
static constexpr unsigned long MAKS_CISZA_CZUJNIKA_TEMP_MS = 3 * OKRES_TEMPERATURY_MS;
static constexpr unsigned long OKRES_PONOWNEGO_WYKRYWANIA_MS = 5000;
static constexpr unsigned long CZAS_POTWIERDZENIA_ALARMU_MS = 5000;

static constexpr float PROG_WYPADNIECIA_C = 30.0;
static constexpr float PROG_ZMIANY_C = 0.1;
#if TRYB_DEMO
static constexpr unsigned long CZAS_BEZ_ZMIAN_MS = 15000;
static constexpr unsigned long MAKS_CZAS_POMIARU_TEMP_MS = 30000;
#else
static constexpr unsigned long CZAS_BEZ_ZMIAN_MS = 60000;
static constexpr unsigned long MAKS_CZAS_POMIARU_TEMP_MS = 600000;
#endif

static constexpr unsigned long OKRES_HISTORII_SPO2_MS = 10000;
static constexpr int ROZMIAR_HISTORII_SPO2 = 18;

static constexpr int BRAK_ODCZYTU = -1;

static constexpr int STAN_TEMP_POMIAR = 0;
static constexpr int STAN_TEMP_OK = 1;
static constexpr int STAN_TEMP_POPRAW = 2;

static constexpr int ALARM_BRAK = 0;
static constexpr int ALARM_POGORSZENIE = 1;
static constexpr int ALARM_POPRAW_CZUJNIK = 3;

static constexpr int PUNKTY_KRYTYCZNE = 3;
static constexpr int PROG_SUMY_ALARMU = 5;
static constexpr int WZROST_WYNIKU_PRZERYWAJACY_WYCISZENIE = 2;
static constexpr int SPADEK_SPO2_ALARMU = 5;

static constexpr char KOLOR_CZARNY = 'K';
static constexpr bool WYPISUJ_STAN = true;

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

static TMP117 czujnikTemp;
static MAX30105 czujnikPulsu;
static bool jestTemp = false;
static bool jestPuls = false;
static unsigned long ostatniaProbaWykrycia = 0;

static long ostatnieIr = 0;
static unsigned long czasOstatniejProbki = 0;
static unsigned long czasProbkiMs = 0;
static unsigned long palecOd = 0;

static int ostatnieUderzenia[LICZBA_UDEROW_DO_SREDNIEJ];
static int indeksUderzenia = 0;
static int liczbaUderzen = 0;
static int odrzuconeZRzedu = 0;
static unsigned long czasOstatniegoUderzenia = 0;
static unsigned long czasOstatniegoPrzyjetegoUderzenia = 0;

static uint32_t buforIr[ROZMIAR_BUFORA_SPO2];
static uint32_t buforRed[ROZMIAR_BUFORA_SPO2];
static int liczbaProbekSpo2 = 0;
static uint32_t sumaIr = 0;
static uint32_t sumaRed = 0;
static int liczbaDoUsrednienia = 0;
static int wynikiSpo2[LICZBA_WYNIKOW_SPO2];
static int indeksWynikuSpo2 = 0;
static int liczbaWynikowSpo2 = 0;

static unsigned long ostatniOdczytTemp = 0;
static unsigned long czasOstatniejTemperatury = 0;
static bool trwaPomiarTemp = false;
static float odniesienieTemp = NAN;
static unsigned long odniesienieTempOd = 0;
static unsigned long pomiarTempOd = 0;

static int historiaSpo2[ROZMIAR_HISTORII_SPO2];
static int indeksHistoriiSpo2 = 0;
static unsigned long ostatniZapisHistoriiSpo2 = 0;

static unsigned long znaneWyciszenieDo = 0;
static Wyciszenie wyciszenie = {false, BRAK_ODCZYTU, {0, 0, 0}};
static Punkty ostatniePunkty = {0, 0, 0};

static int kandydatAlarmu = ALARM_BRAK;
static unsigned long kandydatAlarmuOd = 0;
static unsigned long ostatniaOcena = 0;

static int punktySpo2(int wartosc) {
  if (wartosc == BRAK_ODCZYTU) return 0;
  if (wartosc <= 91) return 3;
  if (wartosc <= 93) return 2;
  if (wartosc <= 95) return 1;
  return 0;
}

static int punktyTetna(int wartosc) {
  if (wartosc == BRAK_ODCZYTU) return 0;
  if (wartosc <= 40) return 3;
  if (wartosc <= 50) return 1;
  if (wartosc <= 90) return 0;
  if (wartosc <= 110) return 1;
  if (wartosc <= 130) return 2;
  return 3;
}

static int punktyTemperatury(float wartosc) {
  if (isnan(wartosc)) return 0;
  if (wartosc <= 35.0) return 3;
  if (wartosc <= 36.0) return 1;
  if (wartosc <= 38.0) return 0;
  if (wartosc <= 39.0) return 1;
  return 2;
}

static bool temperaturaLiczySie(const Pomiar &p) {
  return p.palec && p.stanTemp == STAN_TEMP_OK && !isnan(p.temperatura);
}

static Punkty policzPunkty(const Pomiar &p) {
  Punkty punkty;
  punkty.spo2 = punktySpo2(p.spo2);
  punkty.tetno = punktyTetna(p.tetno);
  punkty.temperatura = temperaturaLiczySie(p) ? punktyTemperatury(p.temperatura) : 0;
  return punkty;
}

static int policzWynik(const Pomiar &p, const Punkty &punkty) {
  bool jestCokolwiek = p.tetno != BRAK_ODCZYTU || p.spo2 != BRAK_ODCZYTU || temperaturaLiczySie(p);
  if (!jestCokolwiek) return BRAK_ODCZYTU;
  return punkty.spo2 + punkty.tetno + punkty.temperatura;
}

static bool maPunktyKrytyczne(const Punkty &punkty) {
  return punkty.spo2 == PUNKTY_KRYTYCZNE || punkty.tetno == PUNKTY_KRYTYCZNE ||
         punkty.temperatura == PUNKTY_KRYTYCZNE;
}

static bool czySpadekSpo2(int najwyzszeSpo2ZOkna, int wartosc) {
  if (najwyzszeSpo2ZOkna == BRAK_ODCZYTU || wartosc == BRAK_ODCZYTU) return false;
  return najwyzszeSpo2ZOkna - wartosc >= SPADEK_SPO2_ALARMU;
}

static bool nowoKrytyczny(int teraz, int przyWyciszeniu) {
  return teraz == PUNKTY_KRYTYCZNE && przyWyciszeniu < PUNKTY_KRYTYCZNE;
}

static bool czyPrzerwacWyciszenie(const Wyciszenie &w, int wynikTeraz, const Punkty &punkty) {
  if (wynikTeraz != BRAK_ODCZYTU && w.wynikPrzy != BRAK_ODCZYTU &&
      wynikTeraz >= w.wynikPrzy + WZROST_WYNIKU_PRZERYWAJACY_WYCISZENIE) {
    return true;
  }
  return nowoKrytyczny(punkty.spo2, w.punktyPrzy.spo2) ||
         nowoKrytyczny(punkty.tetno, w.punktyPrzy.tetno) ||
         nowoKrytyczny(punkty.temperatura, w.punktyPrzy.temperatura);
}

static Ocena ocen(const Pomiar &p, char kolorPacjenta, const Wyciszenie &w, bool spadekSpo2) {
  Punkty punkty = policzPunkty(p);
  Ocena ocena;
  ocena.wynik = policzWynik(p, punkty);
  ocena.kodAlarmu = ALARM_BRAK;

  if (kolorPacjenta == KOLOR_CZARNY) return ocena;
  if (w.aktywne && !czyPrzerwacWyciszenie(w, ocena.wynik, punkty)) return ocena;

  bool pogorszenie = ocena.wynik >= PROG_SUMY_ALARMU || maPunktyKrytyczne(punkty) || spadekSpo2;
  if (pogorszenie) {
    ocena.kodAlarmu = ALARM_POGORSZENIE;
  } else if (!p.palec || p.stanTemp == STAN_TEMP_POPRAW) {
    ocena.kodAlarmu = ALARM_POPRAW_CZUJNIK;
  }
  return ocena;
}

static void wyczyscPomiaryPulsu() {
  palecOd = 0;
  liczbaUderzen = 0;
  indeksUderzenia = 0;
  odrzuconeZRzedu = 0;
  czasOstatniegoUderzenia = 0;
  czasOstatniegoPrzyjetegoUderzenia = 0;
  liczbaProbekSpo2 = 0;
  sumaIr = 0;
  sumaRed = 0;
  liczbaDoUsrednienia = 0;
  liczbaWynikowSpo2 = 0;
  indeksWynikuSpo2 = 0;
}

static int sredniaUderzen() {
  int suma = 0;
  for (int i = 0; i < liczbaUderzen; i++) suma += ostatnieUderzenia[i];
  return suma / liczbaUderzen;
}

static void dodajUderzenie(int tetnoZUderzenia) {
  if (liczbaUderzen == LICZBA_UDEROW_DO_SREDNIEJ) {
    int srednia = sredniaUderzen();
    bool odstaje = abs(tetnoZUderzenia - srednia) * 100 > srednia * MAKS_ODCHYLENIE_UDERZENIA_PROC;
    if (odstaje) {
      odrzuconeZRzedu++;
      if (odrzuconeZRzedu < MAKS_ODRZUCONYCH_Z_RZEDU) return;
      liczbaUderzen = 0;
      indeksUderzenia = 0;
    }
  }
  odrzuconeZRzedu = 0;
  ostatnieUderzenia[indeksUderzenia] = tetnoZUderzenia;
  indeksUderzenia = (indeksUderzenia + 1) % LICZBA_UDEROW_DO_SREDNIEJ;
  if (liczbaUderzen < LICZBA_UDEROW_DO_SREDNIEJ) liczbaUderzen++;
  czasOstatniegoPrzyjetegoUderzenia = millis();
}

static void sprawdzUderzenie(long ir) {
  if (!checkForBeat(ir)) return;

  bool pierwszeUderzenie = czasOstatniegoUderzenia == 0;
  unsigned long odstep = czasProbkiMs - czasOstatniegoUderzenia;
  czasOstatniegoUderzenia = czasProbkiMs;
  if (pierwszeUderzenie || odstep == 0) return;

  int tetnoZUderzenia = 60000 / odstep;
  if (tetnoZUderzenia < MIN_TETNO || tetnoZUderzenia > MAX_TETNO) return;
  dodajUderzenie(tetnoZUderzenia);
}

static int aktualneTetno() {
  if (liczbaUderzen < MIN_UDEROW_DO_WYNIKU) return BRAK_ODCZYTU;
  if (millis() - czasOstatniegoPrzyjetegoUderzenia > MAKS_PRZERWA_MIEDZY_UDERZENIAMI_MS) return BRAK_ODCZYTU;
  return sredniaUderzen();
}

static void dodajWynikSpo2(int wartosc) {
  if (wartosc < MIN_SPO2 || wartosc > MAX_SPO2) return;
  wynikiSpo2[indeksWynikuSpo2] = wartosc;
  indeksWynikuSpo2 = (indeksWynikuSpo2 + 1) % LICZBA_WYNIKOW_SPO2;
  if (liczbaWynikowSpo2 < LICZBA_WYNIKOW_SPO2) liczbaWynikowSpo2++;
}

static int medianaSpo2() {
  if (liczbaWynikowSpo2 == 0) return BRAK_ODCZYTU;
  int posortowane[LICZBA_WYNIKOW_SPO2];
  for (int i = 0; i < liczbaWynikowSpo2; i++) {
    int wartosc = wynikiSpo2[i];
    int j = i;
    while (j > 0 && posortowane[j - 1] > wartosc) {
      posortowane[j] = posortowane[j - 1];
      j--;
    }
    posortowane[j] = wartosc;
  }
  return posortowane[liczbaWynikowSpo2 / 2];
}

static void policzSpo2() {
  int32_t wynikSpo2;
  int8_t spo2Poprawne;
  int32_t wynikTetna;
  int8_t tetnoPoprawne;
  maxim_heart_rate_and_oxygen_saturation(buforIr, ROZMIAR_BUFORA_SPO2, buforRed, &wynikSpo2, &spo2Poprawne,
                                         &wynikTetna, &tetnoPoprawne);
  if (spo2Poprawne) dodajWynikSpo2(wynikSpo2);

  for (int i = PRZESUNIECIE_BUFORA_SPO2; i < ROZMIAR_BUFORA_SPO2; i++) {
    buforIr[i - PRZESUNIECIE_BUFORA_SPO2] = buforIr[i];
    buforRed[i - PRZESUNIECIE_BUFORA_SPO2] = buforRed[i];
  }
  liczbaProbekSpo2 = ROZMIAR_BUFORA_SPO2 - PRZESUNIECIE_BUFORA_SPO2;
}

static void dodajDoBuforaSpo2(uint32_t ir, uint32_t red) {
  sumaIr += ir;
  sumaRed += red;
  liczbaDoUsrednienia++;
  if (liczbaDoUsrednienia < PROBKI_NA_JEDNA_DO_SPO2) return;

  buforIr[liczbaProbekSpo2] = sumaIr / PROBKI_NA_JEDNA_DO_SPO2;
  buforRed[liczbaProbekSpo2] = sumaRed / PROBKI_NA_JEDNA_DO_SPO2;
  liczbaProbekSpo2++;
  sumaIr = 0;
  sumaRed = 0;
  liczbaDoUsrednienia = 0;

  if (liczbaProbekSpo2 == ROZMIAR_BUFORA_SPO2) policzSpo2();
}

static void obsluzProbke(uint32_t ir, uint32_t red) {
  ostatnieIr = ir;
  czasOstatniejProbki = millis();
  czasProbkiMs += OKRES_PROBKI_MS;

  if (ir < PROG_PALCA_IR) {
    wyczyscPomiaryPulsu();
    return;
  }

  if (palecOd == 0) palecOd = millis();
  if (millis() - palecOd < CZAS_USTALANIA_PALCA_MS) return;

  sprawdzUderzenie(ir);
  dodajDoBuforaSpo2(ir, red);
}

static bool palecNaCzujniku() {
  return jestPuls && ostatnieIr >= PROG_PALCA_IR && palecOd != 0;
}

static bool jestNaSzynie(TwoWire& szyna, uint8_t adres) {
  szyna.beginTransmission(adres);
  return szyna.endTransmission() == 0;
}

static void skanujSzyne(TwoWire& szyna, int sda, int scl) {
  Serial.printf("[czujniki] I2C SDA %d / SCL %d:", sda, scl);
  int ile = 0;
  for (uint8_t adres = 1; adres < 127; adres++) {
    if (!jestNaSzynie(szyna, adres)) continue;
    ile++;
    const char* nazwa = adres == ADRES_MAX30102 ? " (MAX30102)" : (adres >= 0x48 && adres <= 0x4B ? " (TMP117)" : "");
    Serial.printf(" 0x%02X%s", adres, nazwa);
  }
  Serial.println(ile ? "" : " nic - sprawdz SDA/SCL, 3V3 i GND czujnika");
}

static void uruchomCzujnikPulsu() {
  if (jestNaSzynie(Wire1, ADRES_MAX30102)) {
    jestPuls = czujnikPulsu.begin(Wire1, I2C_SPEED_STANDARD);
  } else if (jestNaSzynie(Wire, ADRES_MAX30102)) {
    jestPuls = czujnikPulsu.begin(Wire, I2C_SPEED_STANDARD);
  } else {
    jestPuls = false;
  }
  if (!jestPuls) return;
  czujnikPulsu.setup(JASNOSC_DIOD, USREDNIANIE_W_CZUJNIKU, TRYB_DIOD_RED_IR, CZESTOTLIWOSC_PROBKOWANIA,
                     SZEROKOSC_IMPULSU, ZAKRES_ADC);
  czasOstatniejProbki = millis();
  wyczyscPomiaryPulsu();
}

static void uruchomCzujnikTemp() {
  jestTemp = false;
  for (TwoWire* szyna : {&Wire, &Wire1}) {
    for (uint8_t adres : ADRESY_TMP117) {
      if (!jestNaSzynie(*szyna, adres)) continue;
      jestTemp = czujnikTemp.begin(adres, *szyna);
      if (jestTemp) break;
    }
    if (jestTemp) break;
  }
  if (jestTemp) czasOstatniejTemperatury = millis();
}

static void odczytajPuls() {
  if (!jestPuls) return;
  czujnikPulsu.check();
  while (czujnikPulsu.available()) {
    obsluzProbke(czujnikPulsu.getFIFOIR(), czujnikPulsu.getFIFORed());
    czujnikPulsu.nextSample();
  }
  if (millis() - czasOstatniejProbki > MAKS_CISZA_CZUJNIKA_PULSU_MS) {
    jestPuls = false;
    ostatnieIr = 0;
    wyczyscPomiaryPulsu();
  }
}

static void aktualizujStanTemp(float wartosc, unsigned long teraz) {
  if (wartosc < PROG_WYPADNIECIA_C) {
    stanTemp = STAN_TEMP_POPRAW;
    trwaPomiarTemp = false;
    return;
  }

  if (!trwaPomiarTemp) {
    stanTemp = STAN_TEMP_POMIAR;
    trwaPomiarTemp = true;
    odniesienieTemp = wartosc;
    odniesienieTempOd = teraz;
    pomiarTempOd = teraz;
    return;
  }

  if (stanTemp == STAN_TEMP_OK) return;

  if (fabs(wartosc - odniesienieTemp) >= PROG_ZMIANY_C) {
    odniesienieTemp = wartosc;
    odniesienieTempOd = teraz;
  }

  bool ustabilizowana = teraz - odniesienieTempOd >= CZAS_BEZ_ZMIAN_MS;
  bool koniecCzasu = teraz - pomiarTempOd >= MAKS_CZAS_POMIARU_TEMP_MS;
  if (ustabilizowana || koniecCzasu) stanTemp = STAN_TEMP_OK;
}

static void odczytajTemperature() {
  if (!jestTemp) return;
  unsigned long teraz = millis();
  if (teraz - ostatniOdczytTemp < OKRES_TEMPERATURY_MS) return;
  ostatniOdczytTemp = teraz;

  if (czujnikTemp.dataReady()) {
    temperatura = czujnikTemp.readTempC();
    czasOstatniejTemperatury = teraz;
    aktualizujStanTemp(temperatura, teraz);
    return;
  }

  if (teraz - czasOstatniejTemperatury > MAKS_CISZA_CZUJNIKA_TEMP_MS) {
    jestTemp = false;
    temperatura = NAN;
    stanTemp = STAN_TEMP_POPRAW;
    trwaPomiarTemp = false;
  }
}

static void ponawiajWykrywanie() {
  if (jestPuls && jestTemp) return;
  if (millis() - ostatniaProbaWykrycia < OKRES_PONOWNEGO_WYKRYWANIA_MS) return;
  ostatniaProbaWykrycia = millis();
  if (!jestPuls) uruchomCzujnikPulsu();
  if (!jestTemp) uruchomCzujnikTemp();
}

static void zapiszHistorieSpo2() {
  if (millis() - ostatniZapisHistoriiSpo2 < OKRES_HISTORII_SPO2_MS) return;
  ostatniZapisHistoriiSpo2 = millis();
  historiaSpo2[indeksHistoriiSpo2] = spo2;
  indeksHistoriiSpo2 = (indeksHistoriiSpo2 + 1) % ROZMIAR_HISTORII_SPO2;
}

static int najwyzszeSpo2ZHistorii() {
  int najwyzsze = BRAK_ODCZYTU;
  for (int i = 0; i < ROZMIAR_HISTORII_SPO2; i++) {
    if (historiaSpo2[i] > najwyzsze) najwyzsze = historiaSpo2[i];
  }
  return najwyzsze;
}

static void aktualizujWyciszenie() {
  if (wyciszenieDo != znaneWyciszenieDo) {
    znaneWyciszenieDo = wyciszenieDo;
    wyciszenie.wynikPrzy = wynikPrzyWyciszeniu;
    wyciszenie.punktyPrzy = ostatniePunkty;
  }
  wyciszenie.aktywne = wyciszenieDo != 0 && (long)(wyciszenieDo - millis()) > 0;
}

static void ustawKodAlarmu(int proponowany) {
  unsigned long teraz = millis();
  if (proponowany == kodAlarmu || proponowany == ALARM_BRAK) {
    kodAlarmu = proponowany;
    kandydatAlarmu = proponowany;
    return;
  }
  if (proponowany != kandydatAlarmu) {
    kandydatAlarmu = proponowany;
    kandydatAlarmuOd = teraz;
    return;
  }
  if (teraz - kandydatAlarmuOd >= CZAS_POTWIERDZENIA_ALARMU_MS) {
    kodAlarmu = proponowany;
    nowyAlarm = true;
  }
}

static const char *nazwaStanuTemp() {
  if (stanTemp == STAN_TEMP_OK) return "ok";
  if (stanTemp == STAN_TEMP_POPRAW) return "popraw";
  return "pomiar";
}

static void wypiszStan() {
  Serial.printf("[czujniki] HR=%d SpO2=%d T=%.2f(%s) IR=%ld palec=%d wynik=%d alarm=%d", tetno, spo2, temperatura,
                nazwaStanuTemp(), ostatnieIr, palecNaCzujniku(), wynik, kodAlarmu);
  if (kandydatAlarmu != kodAlarmu) Serial.printf(" (za chwile alarm=%d)", kandydatAlarmu);
  if (wyciszenie.aktywne) Serial.printf(" wyciszony jeszcze %lu s", (wyciszenieDo - millis()) / 1000);
  if (!jestPuls) Serial.print(" BRAK MAX30102");
  if (!jestTemp) Serial.print(" BRAK TMP117");
  Serial.println();
}

static void ocenStan() {
  bool palec = palecNaCzujniku();
  tetno = palec ? aktualneTetno() : BRAK_ODCZYTU;
  spo2 = palec ? medianaSpo2() : BRAK_ODCZYTU;
  zapiszHistorieSpo2();
  aktualizujWyciszenie();

  Pomiar p = {tetno, spo2, temperatura, stanTemp, palec};
  bool spadekSpo2 = czySpadekSpo2(najwyzszeSpo2ZHistorii(), spo2);
  Ocena ocena = ocen(p, kolor, wyciszenie, spadekSpo2);
  ostatniePunkty = policzPunkty(p);
  wynik = ocena.wynik;
  ustawKodAlarmu(ocena.kodAlarmu);

  if (WYPISUJ_STAN) wypiszStan();
}

void czujnikiStart() {
  for (int i = 0; i < ROZMIAR_HISTORII_SPO2; i++) historiaSpo2[i] = BRAK_ODCZYTU;
  Wire.begin(PIN_I2C_TEMP_SDA, PIN_I2C_TEMP_SCL, CZESTOTLIWOSC_I2C);
  Wire1.begin(PIN_I2C_PULS_SDA, PIN_I2C_PULS_SCL, CZESTOTLIWOSC_I2C);
  skanujSzyne(Wire, PIN_I2C_TEMP_SDA, PIN_I2C_TEMP_SCL);
  skanujSzyne(Wire1, PIN_I2C_PULS_SDA, PIN_I2C_PULS_SCL);
  uruchomCzujnikTemp();
  uruchomCzujnikPulsu();
  ostatniaProbaWykrycia = millis();
  ostatniOdczytTemp = millis() - OKRES_TEMPERATURY_MS;
  Serial.printf("[czujniki] TMP117: %s, MAX30102: %s\n", jestTemp ? "OK" : "BRAK", jestPuls ? "OK" : "BRAK");
}

void czujnikiOdczyt() {
  odczytajPuls();
  odczytajTemperature();
  ponawiajWykrywanie();

  if (millis() - ostatniaOcena < OKRES_OCENY_MS) return;
  ostatniaOcena = millis();
  ocenStan();
}
