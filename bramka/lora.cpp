#include "lora.h"
#include "strona.h"

#include <SPI.h>
#include <LoRa.h>

// ---------- Ustawienia (identyczne jak w zawieszce v2) ----------

static constexpr int PIN_LORA_NSS = 5;
static constexpr int PIN_LORA_RST = 6;
static constexpr int PIN_LORA_DIO0 = 7;
static constexpr int PIN_SPI_SCK = 12;
static constexpr int PIN_SPI_MISO = 13;
static constexpr int PIN_SPI_MOSI = 11;

static constexpr long CZESTOTLIWOSC_HZ = 434E6;
static constexpr int SPREADING_FACTOR = 9;
static constexpr long SZEROKOSC_PASMA_HZ = 125E3;
static constexpr int CODING_RATE = 5;
static constexpr int SYNC_WORD = 0x3A;
static constexpr int MOC_DBM = 10;

static constexpr unsigned long MIN_ODSTEP_NADAWANIA_MS = 300;
static constexpr unsigned long MIN_OPOZNIENIE_ODPOWIEDZI_MS = 50;    // zawieszka musi skonczyc nadawanie
static constexpr unsigned long MAKS_OPOZNIENIE_ODPOWIEDZI_MS = 300;
static constexpr unsigned long OKRES_POWTORKI_MS = 3000;             // komenda bez "OK" idzie jeszcze raz
static constexpr unsigned long MAKS_PRZESUNIECIE_POWTORKI_MS = 1000; // zeby nie trafiac w zawieszke co 3 s
static constexpr int MAKS_PROB_KOMENDY = 10;
static constexpr int MAKS_WYSYLEK = 12;
static constexpr int MAKS_DLUGOSC_WIADOMOSCI = 200;

// ---------- Kolejka wysylek: ACK (jedna proba) i komendy z tabletu (do skutku) ----------

struct Wysylka {
  bool uzyta = false;
  String tekst;            // np. "TRI;P1;KOLOR;R"
  String id;               // "P1"
  String typ;              // "ACK", "KOLOR", "DANE", "ZNAJDZ"
  int probyZostalo = 0;
  unsigned long wyslijPo = 0;
};

static Wysylka wysylki[MAKS_WYSYLEK];
static bool radioDziala = false;
static bool trwaNadawanie = false;
static unsigned long ostatnieNadawanie = 0;

static String pole(const String& tekst, int numer) {
  int start = 0;
  for (int i = 0; i < numer; i++) {
    start = tekst.indexOf(';', start) + 1;
    if (start == 0) return "";
  }
  int koniec = tekst.indexOf(';', start);
  return koniec < 0 ? tekst.substring(start) : tekst.substring(start, koniec);
}

static unsigned long losoweOpoznienie() {
  return random(MIN_OPOZNIENIE_ODPOWIEDZI_MS, MAKS_OPOZNIENIE_ODPOWIEDZI_MS + 1);
}

// nowa wysylka tego samego typu dla tej samej zawieszki zastepuje stara (np. dwa razy zmieniony kolor)
static void zaplanuj(const String& tekst, const String& id, const String& typ, int proby) {
  Wysylka* miejsce = nullptr;
  for (Wysylka& w : wysylki) {
    if (w.uzyta && w.id == id && w.typ == typ) { miejsce = &w; break; }
  }
  if (!miejsce) {
    for (Wysylka& w : wysylki) {
      if (!w.uzyta) { miejsce = &w; break; }
    }
  }
  if (!miejsce) {
    Serial.println("[lora] kolejka pelna, pomijam: " + tekst);
    return;
  }
  miejsce->uzyta = true;
  miejsce->tekst = tekst;
  miejsce->id = id;
  miejsce->typ = typ;
  miejsce->probyZostalo = proby;
  miejsce->wyslijPo = millis() + losoweOpoznienie();
}

static void usunWysylke(const String& id, const String& typ) {
  for (Wysylka& w : wysylki) {
    if (w.uzyta && w.id == id && w.typ == typ) w.uzyta = false;
  }
}

// ---------- Radio ----------

// nadajemy bez czekania (endPacket(true)); beginPacket() zwraca 0, dopoki poprzednia wiadomosc leci
static bool radioWolne() {
  if (!trwaNadawanie) return true;
  if (!LoRa.beginPacket()) return false;
  trwaNadawanie = false;
  return true;
}

static bool nadaj(const String& tekst) {
  if (!radioWolne()) return false;
  if (millis() - ostatnieNadawanie < MIN_ODSTEP_NADAWANIA_MS) return false;
  if (tekst.length() == 0 || tekst.length() > MAKS_DLUGOSC_WIADOMOSCI) return true;
  if (!LoRa.beginPacket()) return false;
  LoRa.print(tekst);
  LoRa.endPacket(true);
  trwaNadawanie = true;
  ostatnieNadawanie = millis();
  Serial.println("[lora TX] " + tekst);
  return true;
}

static void obsluzWiadomosc(const String& linia, int rssi) {
  Serial.printf("[lora RX %d dBm] %s\n", rssi, linia.c_str());
  if (!linia.startsWith("TRI;")) return;   // inne druzyny

  String id = pole(linia, 1);
  String drugie = pole(linia, 2);

  if (drugie == "OK") {
    usunWysylke(id, pole(linia, 3));     // zawieszka potwierdzila KOLOR / DANE / ZNAJDZ
  } else if (drugie.length() > 0 && isDigit(drugie[0])) {
    zaplanuj("TRI;" + id + ";ACK;" + drugie, id, "ACK", 1);   // pomiar: potwierdzamy jego numer
  } else {
    return;                               // ACK/KOLOR/... od innej bramki - nie dla nas
  }
  stronaOdebrano(linia, rssi);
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
  obsluzWiadomosc(linia, LoRa.packetRssi());
}

// komendy z tabletu, np. "TRI;P3;KOLOR;R" -> do kolejki, powtarzane az do "OK"
static void przyjmijKomendyZTabletu() {
  while (stronaJestKomenda()) {
    String komenda = stronaPobierzKomende();
    zaplanuj(komenda, pole(komenda, 1), pole(komenda, 2), MAKS_PROB_KOMENDY);
  }
}

// jedna wysylka na obieg petli
static void nadajNastepna() {
  for (Wysylka& w : wysylki) {
    if (!w.uzyta || (long)(millis() - w.wyslijPo) < 0) continue;
    if (!nadaj(w.tekst)) return;          // radio zajete - sprobujemy w nastepnym obiegu
    w.probyZostalo--;
    if (w.probyZostalo <= 0) {
      if (w.typ != "ACK") Serial.printf("[lora] %s %s nie dotarlo - zawieszka nie odpowiada\n", w.id.c_str(), w.typ.c_str());
      w.uzyta = false;
    } else {
      w.wyslijPo = millis() + OKRES_POWTORKI_MS + random(MAKS_PRZESUNIECIE_POWTORKI_MS + 1);
    }
    return;
  }
}

// ---------- Start i petla ----------

void loraStart() {
  randomSeed(esp_random());
  SPI.begin(PIN_SPI_SCK, PIN_SPI_MISO, PIN_SPI_MOSI);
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
  Serial.println(radioDziala ? "[lora] Ra-02 OK, nasluchuje na 434 MHz"
                             : "[lora] Ra-02 BRAK - sprawdz kable, 3V3 i antene (strona dziala dalej)");
}

void loraObsluga() {
  przyjmijKomendyZTabletu();
  if (!radioDziala) return;
  odbierz();
  nadajNastepna();
}
