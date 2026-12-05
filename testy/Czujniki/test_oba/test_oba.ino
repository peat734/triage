#include <Wire.h>
#include <SparkFun_TMP117.h>
#include "MAX30105.h"
#include "heartRate.h"
#include "spo2_algorithm.h"

const int PIN_SDA_TEMP = 21;
const int PIN_SCL_TEMP = 22;
const int PIN_SDA_PULS = 5;
const int PIN_SCL_PULS = 18;
const uint32_t CZESTOTLIWOSC_I2C = 100000;
const uint8_t ADRES_TMP117 = 0x49;

const byte JASNOSC_DIOD = 0x1F;
const byte USREDNIANIE_W_CZUJNIKU = 4;
const byte TRYB_DIOD_RED_IR = 2;
const int CZESTOTLIWOSC_PROBKOWANIA = 400;
const int SZEROKOSC_IMPULSU = 411;
const int ZAKRES_ADC = 4096;

const long PROG_PALCA_IR = 50000;
const unsigned long CZAS_USTALANIA_PALCA_MS = 2000;
const int MIN_TETNO = 30;
const int MAX_TETNO = 220;
const int LICZBA_UDEROW_DO_SREDNIEJ = 4;

const int ROZMIAR_BUFORA_SPO2 = 100;
const int PRZESUNIECIE_BUFORA_SPO2 = 25;
const int PROBKI_NA_JEDNA_DO_SPO2 = 4;

const unsigned long OKRES_WYPISYWANIA_MS = 1000;
const unsigned long OKRES_TEMPERATURY_MS = 5000;

TMP117 czujnikTemp;
MAX30105 czujnikPulsu;
bool jestTemp = false;
bool jestPuls = false;

float temperatura = NAN;
unsigned long ostatniOdczytTemp = 0;

long ostatnieIr = 0;
unsigned long palecOd = 0;

int ostatnieUderzenia[LICZBA_UDEROW_DO_SREDNIEJ];
int indeksUderzenia = 0;
int liczbaUderzen = 0;
unsigned long czasOstatniegoUderzenia = 0;
int tetno = -1;

uint32_t buforIr[ROZMIAR_BUFORA_SPO2];
uint32_t buforRed[ROZMIAR_BUFORA_SPO2];
int liczbaProbekSpo2 = 0;
uint32_t sumaIr = 0;
uint32_t sumaRed = 0;
int liczbaDoUsrednienia = 0;
int spo2 = -1;
int tetnoMaxim = -1;

unsigned long ostatnieWypisanie = 0;

void wyczyscPomiaryPulsu() {
  palecOd = 0;
  liczbaUderzen = 0;
  indeksUderzenia = 0;
  czasOstatniegoUderzenia = 0;
  tetno = -1;
  liczbaProbekSpo2 = 0;
  sumaIr = 0;
  sumaRed = 0;
  liczbaDoUsrednienia = 0;
  spo2 = -1;
  tetnoMaxim = -1;
}

void sprawdzUderzenie(long ir) {
  if (!checkForBeat(ir)) return;

  unsigned long teraz = millis();
  bool pierwszeUderzenie = czasOstatniegoUderzenia == 0;
  unsigned long odstep = teraz - czasOstatniegoUderzenia;
  czasOstatniegoUderzenia = teraz;
  if (pierwszeUderzenie) return;

  int tetnoZUderzenia = 60000 / odstep;
  if (tetnoZUderzenia < MIN_TETNO || tetnoZUderzenia > MAX_TETNO) return;

  ostatnieUderzenia[indeksUderzenia] = tetnoZUderzenia;
  indeksUderzenia = (indeksUderzenia + 1) % LICZBA_UDEROW_DO_SREDNIEJ;
  if (liczbaUderzen < LICZBA_UDEROW_DO_SREDNIEJ) liczbaUderzen++;

  int suma = 0;
  for (int i = 0; i < liczbaUderzen; i++) suma += ostatnieUderzenia[i];
  tetno = suma / liczbaUderzen;
}

void policzSpo2() {
  int32_t wynikSpo2;
  int8_t spo2Poprawne;
  int32_t wynikTetna;
  int8_t tetnoPoprawne;
  maxim_heart_rate_and_oxygen_saturation(buforIr, ROZMIAR_BUFORA_SPO2, buforRed,
                                         &wynikSpo2, &spo2Poprawne, &wynikTetna, &tetnoPoprawne);
  if (spo2Poprawne) spo2 = wynikSpo2;
  if (tetnoPoprawne) tetnoMaxim = wynikTetna;

  for (int i = PRZESUNIECIE_BUFORA_SPO2; i < ROZMIAR_BUFORA_SPO2; i++) {
    buforIr[i - PRZESUNIECIE_BUFORA_SPO2] = buforIr[i];
    buforRed[i - PRZESUNIECIE_BUFORA_SPO2] = buforRed[i];
  }
  liczbaProbekSpo2 = ROZMIAR_BUFORA_SPO2 - PRZESUNIECIE_BUFORA_SPO2;
}

void dodajDoBuforaSpo2(uint32_t ir, uint32_t red) {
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

void obsluzProbke(uint32_t ir, uint32_t red) {
  ostatnieIr = ir;

  if (ir < PROG_PALCA_IR) {
    wyczyscPomiaryPulsu();
    return;
  }

  if (palecOd == 0) palecOd = millis();
  if (millis() - palecOd < CZAS_USTALANIA_PALCA_MS) return;

  sprawdzUderzenie(ir);
  dodajDoBuforaSpo2(ir, red);
}

void odczytajPuls() {
  if (!jestPuls) return;
  czujnikPulsu.check();
  while (czujnikPulsu.available()) {
    obsluzProbke(czujnikPulsu.getFIFOIR(), czujnikPulsu.getFIFORed());
    czujnikPulsu.nextSample();
  }
}

void odczytajTemperature() {
  if (!jestTemp) return;
  if (millis() - ostatniOdczytTemp < OKRES_TEMPERATURY_MS) return;
  ostatniOdczytTemp = millis();
  if (czujnikTemp.dataReady()) temperatura = czujnikTemp.readTempC();
}

void wypiszStan() {
  if (isnan(temperatura)) Serial.print("temp=-  ");
  else Serial.printf("temp=%.2f  ", temperatura);

  if (!jestPuls) {
    Serial.println("puls: brak czujnika");
  } else if (ostatnieIr < PROG_PALCA_IR) {
    Serial.printf("IR=%ld  brak palca\n", ostatnieIr);
  } else if (millis() - palecOd < CZAS_USTALANIA_PALCA_MS) {
    Serial.printf("IR=%ld  palec wykryty, nie ruszaj...\n", ostatnieIr);
  } else {
    Serial.printf("IR=%ld  tetno=%d  tetno_maxim=%d  SpO2=%d\n", ostatnieIr, tetno, tetnoMaxim, spo2);
  }
}

void setup() {
  Serial.begin(115200);
  Wire.begin(PIN_SDA_TEMP, PIN_SCL_TEMP, CZESTOTLIWOSC_I2C);
  Wire1.begin(PIN_SDA_PULS, PIN_SCL_PULS, CZESTOTLIWOSC_I2C);

  jestTemp = czujnikTemp.begin(ADRES_TMP117, Wire);
  Serial.println(jestTemp ? "TMP117: OK" : "TMP117: BRAK (D21, D22, adres 0x49)");

  jestPuls = czujnikPulsu.begin(Wire1, I2C_SPEED_STANDARD);
  Serial.println(jestPuls ? "MAX30102: OK" : "MAX30102: BRAK (D5, D18, adres 0x57)");
  if (!jestPuls) return;

  czujnikPulsu.setup(JASNOSC_DIOD, USREDNIANIE_W_CZUJNIKU, TRYB_DIOD_RED_IR,
                     CZESTOTLIWOSC_PROBKOWANIA, SZEROKOSC_IMPULSU, ZAKRES_ADC);
  Serial.println("Przyloz palec do MAX30102 i trzymaj nieruchomo.");
}

void loop() {
  odczytajPuls();
  odczytajTemperature();

  if (millis() - ostatnieWypisanie >= OKRES_WYPISYWANIA_MS) {
    ostatnieWypisanie = millis();
    wypiszStan();
  }
}
