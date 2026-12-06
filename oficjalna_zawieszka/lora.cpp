#include "lora.h"

#include <LoRa.h>
#include <SPI.h>

#include "ekran.h"
#include "wspolne.h"

static constexpr long CZESTOTLIWOSC_HZ = 434E6;
static constexpr int SPREADING_FACTOR = 9;
static constexpr long SZEROKOSC_PASMA_HZ = 125E3;
static constexpr int CODING_RATE = 5;
static constexpr int SYNC_WORD = 0x3A;
static constexpr int MOC_DBM = 10;

#if TRYB_DEMO
static constexpr unsigned long OKRES_WYSYLKI_MS = 8000;
static constexpr unsigned long MAKS_PRZESUNIECIE_WYSYLKI_MS = 4000;
#else
static constexpr unsigned long OKRES_WYSYLKI_MS = 15000;
static constexpr unsigned long MAKS_PRZESUNIECIE_WYSYLKI_MS = 15000;
#endif
static constexpr unsigned long PIERWSZA_WYSYLKA_MIN_MS = 2000;
static constexpr unsigned long PIERWSZA_WYSYLKA_MAKS_MS = 5000;
static constexpr unsigned long OKRES_POWTORKI_MS = 3000;
static constexpr int MAKS_POWTOREK = 10;
static constexpr unsigned long MIN_ODSTEP_NADAWANIA_MS = 300;
static constexpr unsigned long MIN_OPOZNIENIE_ODPOWIEDZI_MS = 50;
static constexpr unsigned long MAKS_OPOZNIENIE_ODPOWIEDZI_MS = 300;

static constexpr int MAKS_POL = 8;
static constexpr int MAKS_ODPOWIEDZI = 4;
static constexpr int MAKS_DLUGOSC_WIADOMOSCI = 200;


static const char* PREFIKS = "TRI";

static bool radioDziala = false;
static bool trwaNadawanie = false;
static unsigned long ostatnieNadawanie = 0;
static unsigned long nastepnaWysylka = 0;
static uint16_t numerWiadomosci = 0;

static bool czekaNaAck = false;
static uint16_t pierwszyNumerBezAck = 0;
static int liczbaPowtorek = 0;
static unsigned long nastepnaPowtorka = 0;

static String ostatnioWyslanySprawdzil = "";
static uint16_t numerWezwania = 0;
struct Odpowiedz {
  bool uzyta = false;
  String tekst;
  unsigned long wyslijPo = 0;
};

static Odpowiedz odpowiedzi[MAKS_ODPOWIEDZI];

static String liczbaLubBrak(int wartosc) {
  return wartosc < 0 ? String("-") : String(wartosc);
}

static String temperaturaLubBrak() {
  return isnan(temperatura) ? String("-") : String(temperatura, 1);
}

static bool radioWolne() {
  if (!trwaNadawanie) return true;
  if (!LoRa.beginPacket()) return false;
  trwaNadawanie = false;
  return true;
}

static bool nadaj(const String& tekst) {
  if (!radioDziala || !radioWolne()) return false;
  if (millis() - ostatnieNadawanie < MIN_ODSTEP_NADAWANIA_MS) return false;
  if (tekst.length() == 0 || tekst.length() > MAKS_DLUGOSC_WIADOMOSCI) return false;
  if (!LoRa.beginPacket()) return false;
  LoRa.print(tekst);
  LoRa.endPacket(true);
  trwaNadawanie = true;
  ostatnieNadawanie = millis();
  Serial.printf("[LoRa TX] %s\n", tekst.c_str());
  return true;
}

static int kodDoWyslania() {
  if (wezwanie == WEZWANIE_SOS) return KOD_ALARMU_SOS;
  if (kodAlarmu == 1) return kodAlarmu;
  if (wezwanie == WEZWANIE_LEKARZ) return KOD_ALARMU_WEZWANIE;
  return kodAlarmu;
}

static void zaplanujWysylke() {
  nastepnaWysylka = millis() + OKRES_WYSYLKI_MS + random(MAKS_PRZESUNIECIE_WYSYLKI_MS + 1);
}

static bool wyslijPomiar(bool pilne) {
  uint16_t numer = numerWiadomosci + 1;
  String s = PREFIKS;
  s += ';';
  s += ID_ZAWIESZKI;
  s += ';';
  s += numer;
  s += ';';
  s += liczbaLubBrak(tetno);
  s += ';';
  s += liczbaLubBrak(spo2);
  s += ';';
  s += temperaturaLubBrak();
  s += ';';
  s += liczbaLubBrak(wynik);
  s += ';';
  s += kodDoWyslania();
  s += ';';
  s += liczbaLubBrak(bateriaProcent());
  s += ';';
  s += sprawdzil.length() ? sprawdzil : String("-");

  if (!nadaj(s)) return false;
  numerWiadomosci = numer;
  zaplanujWysylke();
  if (pilne) {
    if (!czekaNaAck) {
      czekaNaAck = true;
      pierwszyNumerBezAck = numer;
      liczbaPowtorek = 0;
    }
    nastepnaPowtorka = millis() + OKRES_POWTORKI_MS;
  }
  return true;
}

static void zaplanujOdpowiedz(const char* rodzaj) {
  String tekst = String(PREFIKS) + ";" + ID_ZAWIESZKI + ";OK;" + rodzaj;
  Odpowiedz* wolna = nullptr;
  for (Odpowiedz& o : odpowiedzi) {
    if (o.uzyta && o.tekst == tekst) return;
    if (!o.uzyta && !wolna) wolna = &o;
  }
  if (!wolna) return;
  wolna->uzyta = true;
  wolna->tekst = tekst;
  wolna->wyslijPo = millis() + random(MIN_OPOZNIENIE_ODPOWIEDZI_MS, MAKS_OPOZNIENIE_ODPOWIEDZI_MS + 1);
}

static void wyslijOdpowiedzi() {
  for (Odpowiedz& o : odpowiedzi) {
    if (!o.uzyta || (long)(millis() - o.wyslijPo) < 0) continue;
    if (nadaj(o.tekst)) o.uzyta = false;
    return;
  }
}

static int podziel(const String& linia, String* pola) {
  int liczba = 0;
  int start = 0;
  while (liczba < MAKS_POL) {
    int sredniki = linia.indexOf(';', start);
    if (sredniki < 0) {
      pola[liczba++] = linia.substring(start);
      break;
    }
    pola[liczba++] = linia.substring(start, sredniki);
    start = sredniki + 1;
  }
  return liczba;
}

static bool poprawnyKolor(const String& tekst) {
  if (tekst.length() != 1) return false;
  char c = tekst[0];
  return c == 'G' || c == 'Y' || c == 'R' || c == 'K';
}

static void obsluzWiadomosc(const String& linia) {
  String pola[MAKS_POL];
  int liczba = podziel(linia, pola);
  if (liczba < 3 || pola[0] != PREFIKS || pola[1] != ID_ZAWIESZKI) return;

  Serial.printf("[LoRa RX %d dBm] %s\n", LoRa.packetRssi(), linia.c_str());
  const String& komenda = pola[2];

  if (komenda == "ACK" && liczba >= 4) {
    uint16_t numer = pola[3].toInt();
    if (czekaNaAck && (uint16_t)(numer - pierwszyNumerBezAck) < 0x8000) {
      czekaNaAck = false;
      Serial.printf("[LoRa] bramka potwierdzila nr %u\n", numer);
    }
    if (wezwanie != WEZWANIE_BRAK && !wezwanieDotarlo && (uint16_t)(numer - numerWezwania) < 0x8000) {
      wezwanieDotarlo = true;
      Serial.println("[LoRa] WEZWANIE DOTARLO do bramki");
    }
  } else if (komenda == "KOLOR" && liczba >= 4 && poprawnyKolor(pola[3])) {
    kolor = pola[3][0];
    Serial.printf("[LoRa] kolor -> %c\n", kolor);
    zaplanujOdpowiedz("KOLOR");
  } else if (komenda == "DANE" && liczba >= 4) {
    imie = pola[3];
    miejsce = liczba >= 5 ? pola[4] : String("");
    Serial.printf("[LoRa] dane -> %s, %s\n", imie.c_str(), miejsce.c_str());
    zaplanujOdpowiedz("DANE");
  } else if (komenda == "WEZOK") {
    if (wezwanie != WEZWANIE_BRAK) {
      wezwanie = WEZWANIE_BRAK;
      wezwanieDotarlo = false;
      noweWezwanie = true;
    }
    Serial.println("[LoRa] lekarz przyjal wezwanie (WEZOK)");
    zaplanujOdpowiedz("WEZOK");
  } else if (komenda == "ZNAJDZ") {
    szukanie = true;
    Serial.println("[LoRa] ZNAJDZ - lekarz szuka pacjenta");
    zaplanujOdpowiedz("ZNAJDZ");
  }
}

static void odbierz() {
  if (!radioWolne()) return;
  int rozmiar = LoRa.parsePacket();
  if (rozmiar <= 0) return;
  String linia;
  while (LoRa.available()) {
    char c = (char)LoRa.read();
    if (c != '\r' && c != '\n') linia += c;
  }
  obsluzWiadomosc(linia);
}

static void obsluzPowtorki() {
  if (!czekaNaAck || (long)(millis() - nastepnaPowtorka) < 0) return;
  bool wezwanieCzeka = wezwanie != WEZWANIE_BRAK && !wezwanieDotarlo;
  if (liczbaPowtorek >= MAKS_POWTOREK && !wezwanieCzeka) {
    czekaNaAck = false;
    Serial.println("[LoRa] brak potwierdzenia od bramki, wracam do zwyklej wysylki");
    return;
  }
  if (wyslijPomiar(true)) {
    liczbaPowtorek++;
    Serial.printf("[LoRa] powtorka %d/%d\n", liczbaPowtorek, MAKS_POWTOREK);
  }
}

void loraStart() {
  randomSeed(esp_random());
  LoRa.setSPI(SPI);
  LoRa.setPins(PIN_LORA_NSS, PIN_LORA_RST, PIN_LORA_DIO0);
  radioDziala = LoRa.begin(CZESTOTLIWOSC_HZ);
  if (radioDziala) {
    LoRa.setSpreadingFactor(SPREADING_FACTOR);
    LoRa.setSignalBandwidth(SZEROKOSC_PASMA_HZ);
    LoRa.setCodingRate4(CODING_RATE);
    LoRa.setSyncWord(SYNC_WORD);
    LoRa.setTxPower(MOC_DBM);
    LoRa.enableCrc();
  }
  nastepnaWysylka = millis() + random(PIERWSZA_WYSYLKA_MIN_MS, PIERWSZA_WYSYLKA_MAKS_MS + 1);
  Serial.printf("[LoRa] Ra-02 %s, zawieszka %s\n", radioDziala ? "OK" : "BRAK - sprawdz kable, 3V3 i antene",
                ID_ZAWIESZKI);
}

void loraObsluga() {
  if (!radioDziala) return;

  odbierz();

  wyslijOdpowiedzi();

  if (noweWezwanie && wyslijPomiar(true)) {
    noweWezwanie = false;
    numerWezwania = numerWiadomosci;
    Serial.printf("[LoRa] wezwanie %d wyslane od razu (kod %d)\n", wezwanie, kodDoWyslania());
  }

  if (nowyAlarm && wyslijPomiar(true)) {
    nowyAlarm = false;
    Serial.printf("[LoRa] alarm %d wyslany od razu\n", kodAlarmu);
  }

  if (sprawdzil != ostatnioWyslanySprawdzil && wyslijPomiar(true)) ostatnioWyslanySprawdzil = sprawdzil;

  obsluzPowtorki();

  if ((long)(millis() - nastepnaWysylka) >= 0 && wyslijPomiar(false)) {
    Serial.printf("[LoRa] nastepna wysylka za %lu s\n", (nastepnaWysylka - millis()) / 1000);
  }
}
