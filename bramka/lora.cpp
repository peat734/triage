<<<<<<< HEAD
// =====================================================================
//  lora_lekarz.cpp – logika bramki: radio, odbiór pomiarów od wielu
//  zawieszek, lista pacjentów, kolejka komend z powtórkami, terminal
//
//  Zawieszka -> bramka:  P3;92;95;36.6;2;0;80;L1
//                        (id;tetno;spo2;temp;wynik;alarm;bateria;sprawdzil)
//                        P3;OK;KOLOR / DANE / ZNAJDZ / STOP  (potwierdzenia)
//  Bramka -> zawieszka:  P3;KOLOR;R   P3;DANE;Jan Kowalski;wejscie B
//                        P3;ZNAJDZ    P3;STOP
//                        P3;OK;POMIAR (potwierdzenie alarmu / podpisu NFC)
// =====================================================================
#include "lora_lekarz.h"
#if defined(RADIO_RA02)
  #include <SPI.h>
  #include <LoRa.h>
#endif

#if defined(RADIO_RA02) == defined(RADIO_E220)
  #error "W lora_lekarz.h wybierz dokladnie jedno: RADIO_RA02 albo RADIO_E220"
#endif

#define MAX_MSG_LEN 180

namespace lekarz {

Pacjent pacjenci[MAX_PATIENTS];
void (*onZmiana)(const Pacjent&) = nullptr;
void (*onAlarm)(const Pacjent&) = nullptr;
void (*onPotwierdzone)(const String&, const String&) = nullptr;
void (*onNieDotarlo)(const String&, const String&) = nullptr;

// =====================================================================
//  RADIO
// =====================================================================
static int lastRssi = 0;

#if defined(RADIO_RA02)
static bool radioBegin() {
  SPI.begin(PIN_LORA_SCK, PIN_LORA_MISO, PIN_LORA_MOSI, PIN_LORA_NSS);
  LoRa.setSPI(SPI);
  LoRa.setPins(PIN_LORA_NSS, PIN_LORA_RST, PIN_LORA_DIO0);
  if (!LoRa.begin((long)RA02_FREQ)) return false;
  LoRa.setSpreadingFactor(RA02_SF);
  LoRa.setSignalBandwidth((long)RA02_BW);
  LoRa.setCodingRate4(5);
  LoRa.setSyncWord(RA02_SYNCWORD);
  LoRa.setTxPower(RA02_TXPOWER);
  LoRa.enableCrc();
  return true;
}

static bool radioSend(const String& msg) {
  if (!LoRa.beginPacket()) return false;
  LoRa.print(msg);
  return LoRa.endPacket() == 1;
=======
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
>>>>>>> bramka
}

static bool radioPoll(String& out) {
  int size = LoRa.parsePacket();
  if (size <= 0) return false;
  out = "";
  while (LoRa.available()) {
    char c = (char)LoRa.read();
    if (c != '\r' && c != '\n') out += c;
  }
  lastRssi = LoRa.packetRssi();
  return out.length() > 0;
}

#else  // RADIO_E220 – tryb transparentny, UART 9600, wiadomość kończy '\n'
static String e220Buf;

static void waitAux(uint32_t ms) {
  uint32_t t0 = millis();
  while (digitalRead(PIN_E220_AUX) == LOW && millis() - t0 < ms) delay(1);
}

static bool radioBegin() {
  pinMode(PIN_E220_M0, OUTPUT);
  pinMode(PIN_E220_M1, OUTPUT);
  pinMode(PIN_E220_AUX, INPUT);
  digitalWrite(PIN_E220_M0, LOW);
  digitalWrite(PIN_E220_M1, LOW);
  Serial1.begin(9600, SERIAL_8N1, PIN_E220_RX, PIN_E220_TX);
  delay(50);
  waitAux(2000);
  return digitalRead(PIN_E220_AUX) == HIGH;
}

static bool radioSend(const String& msg) {
  waitAux(1000);
  Serial1.print(msg);
  Serial1.print('\n');
  Serial1.flush();
  delay(5);
  waitAux(3000);
  return true;
}

static bool radioPoll(String& out) {
  while (Serial1.available()) {
    char c = (char)Serial1.read();
    if (c == '\n') {
      if (e220Buf.length()) { out = e220Buf; e220Buf = ""; return true; }
    } else if (c != '\r') {
      e220Buf += c;
      if (e220Buf.length() > MAX_MSG_LEN) e220Buf = "";
    }
  }
  return false;
}
#endif

// =====================================================================
//  POMOCNICZE
// =====================================================================
static String clean(String s, size_t maxLen) {
  s.replace(";", ",");
  s.replace("\n", " ");
  s.replace("\r", " ");
  s.trim();
  if (s.length() > maxLen) s = s.substring(0, maxLen);
  return s;
}

static int split(const String& line, String* f, int maxF) {
  int n = 0, start = 0;
  while (n < maxF) {
    int sep = line.indexOf(';', start);
    if (sep < 0) { f[n++] = line.substring(start); break; }
    f[n++] = line.substring(start, sep);
    start = sep + 1;
  }
  return n;
}

static bool isNumber(const String& s) {
  if (!s.length()) return false;
  for (size_t i = 0; i < s.length(); i++) {
    char c = s[i];
    if (!(isdigit((unsigned char)c) || c == '.' || c == '-')) return false;
  }
  return true;
}

static bool isColor(char c) { return c == 'G' || c == 'Y' || c == 'R' || c == 'K'; }

const char* nazwaKoloru(char c) {
  switch (c) {
    case 'G': return "ZIELONY";
    case 'Y': return "ZOLTY";
    case 'R': return "CZERWONY";
    case 'K': return "CZARNY";
    default:  return "-";
  }
}

// =====================================================================
//  PACJENCI
// =====================================================================
static Pacjent* find(const String& id) {
  for (auto& p : pacjenci) if (p.used && p.id == id) return &p;
  return nullptr;
}

static Pacjent* getOrCreate(const String& id) {
  Pacjent* p = find(id);
  if (p) return p;
  for (auto& q : pacjenci) {
    if (!q.used) {
      q = Pacjent();
      q.used = true;
      q.id = id;
      Serial.printf("[NOWY PACJENT] %s\n", id.c_str());
      return &q;
    }
  }
  Serial.println("[UWAGA] brak miejsca na nowego pacjenta");
  return nullptr;
}

bool czyOnline(const Pacjent& p) {
  return p.pakiety > 0 && millis() - p.ostatnio < NO_SIGNAL_MS;
}

// =====================================================================
//  NADAWANIE I KOLEJKA KOMEND
// =====================================================================
struct Pending {
  bool used = false;
  String id, typ, msg;
  char kolor = '-';
  String imie, miejsce;
  uint8_t proby = 0;
  uint32_t nextAt = 0;
};
static Pending kolejka[MAX_PENDING];
static uint32_t lastTxAt = 0;

static void transmit(const String& msg) {
  if (msg.length() == 0 || msg.length() > MAX_MSG_LEN) return;
  uint32_t since = millis() - lastTxAt;
  if (since < 200) delay(200 - since);
  bool ok = radioSend(msg);
  lastTxAt = millis();
  Serial.printf("[TX] %s%s\n", msg.c_str(), ok ? "" : "  (BLAD NADAWANIA)");
}

bool czeka(const String& id, const String& komenda) {
  for (auto& c : kolejka) if (c.used && c.id == id && c.typ == komenda) return true;
  return false;
}

// nowa komenda tego samego typu dla tego samego pacjenta zastępuje starą
static bool enqueue(Pending cmd) {
  if (cmd.id.length() == 0) return false;
  Pending* slot = nullptr;
  for (auto& c : kolejka) if (c.used && c.id == cmd.id && c.typ == cmd.typ) { slot = &c; break; }
  if (!slot) for (auto& c : kolejka) if (!c.used) { slot = &c; break; }
  if (!slot) { Serial.println("[UWAGA] kolejka komend pelna"); return false; }

  // ZNAJDZ i STOP się wykluczają
  String przeciwna = cmd.typ == "ZNAJDZ" ? "STOP" : (cmd.typ == "STOP" ? "ZNAJDZ" : "");
  if (przeciwna.length())
    for (auto& c : kolejka) if (c.used && c.id == cmd.id && c.typ == przeciwna) c.used = false;

  cmd.used = true;
  cmd.proby = 0;
  cmd.nextAt = 0;
  *slot = cmd;
  return true;
}

bool wyslijKolor(const String& id, char kolor) {
  if (!isColor(kolor)) return false;
  Pending c; c.id = id; c.typ = "KOLOR"; c.kolor = kolor;
  c.msg = id + ";KOLOR;" + String(kolor);
  return enqueue(c);
}

bool wyslijDane(const String& id, const String& imie, const String& miejsce) {
  Pending c; c.id = id; c.typ = "DANE";
  c.imie = clean(imie, MAX_TEXT_LEN);
  c.miejsce = clean(miejsce, MAX_TEXT_LEN);
  c.msg = id + ";DANE;" + c.imie + ";" + c.miejsce;
  return enqueue(c);
}

bool wyslijZnajdz(const String& id) {
  Pending c; c.id = id; c.typ = "ZNAJDZ"; c.msg = id + ";ZNAJDZ";
  return enqueue(c);
}

bool wyslijStop(const String& id) {
  Pending c; c.id = id; c.typ = "STOP"; c.msg = id + ";STOP";
  return enqueue(c);
}

static void processQueue() {
  for (auto& c : kolejka) {
    if (!c.used || millis() < c.nextAt) continue;
    if (c.proby >= CMD_MAX_TRIES) {
      Serial.printf("[NIE DOTARLO] %s %s – zawieszka nie odpowiada\n", c.id.c_str(), c.typ.c_str());
      if (onNieDotarlo) onNieDotarlo(c.id, c.typ);
      c.used = false;
      continue;
    }
    c.proby++;
    transmit(c.msg);
    c.nextAt = millis() + CMD_RETRY_MS + esp_random() % 1000;
    return;   // jedna komenda na obieg – czas na odbiór potwierdzenia
  }
}

// =====================================================================
//  ODBIÓR
// =====================================================================
static void handleData(String* f) {
  Pacjent* p = getOrCreate(f[0]);
  if (!p) return;
  int prevAlarm = p->alarm;
  String prevCheck = p->sprawdzil;

  p->hr = f[1].toInt();
  p->spo2 = f[2].toInt();
  p->temp = f[3].toFloat();
  p->wynik = f[4].toInt();
  p->alarm = f[5].toInt();
  p->bateria = f[6].toInt();
  p->sprawdzil = f[7];
  p->ostatnio = millis();
  p->rssi = lastRssi;
  p->pakiety++;

  bool nowyPodpis = p->sprawdzil != prevCheck && p->sprawdzil != "-";
  if (p->alarm > 0 || nowyPodpis) {
    delay(50 + esp_random() % 250);
    transmit(p->id + ";OK;POMIAR");
  }
  if (nowyPodpis) Serial.printf("[SPRAWDZONY] %s przez %s\n", p->id.c_str(), p->sprawdzil.c_str());
  if (p->alarm > 0 && p->alarm != prevAlarm) {
    Serial.printf("[!!! ALARM !!!] %s: %s\n", p->id.c_str(),
                  p->alarm == 3 ? "popraw czujnik" : "pogorszenie stanu");
    if (onAlarm) onAlarm(*p);
  }
  if (onZmiana) onZmiana(*p);
}

static void handleAck(const String& id, const String& typ) {
  for (auto& c : kolejka) {
    if (!c.used || c.id != id || c.typ != typ) continue;
    Pacjent* p = getOrCreate(id);
    if (p) {
      if (typ == "KOLOR") p->kolor = c.kolor;
      if (typ == "DANE") { p->imie = c.imie; p->miejsce = c.miejsce; }
    }
    c.used = false;
    Serial.printf("[POTWIERDZONE] %s %s\n", id.c_str(), typ.c_str());
    if (onPotwierdzone) onPotwierdzone(id, typ);
    if (p && onZmiana) onZmiana(*p);
  }
}

static void handleRadio(const String& line) {
  Serial.printf("[RX %d dBm] %s\n", lastRssi, line.c_str());
  String f[9];
  int n = split(line, f, 9);
  if (n < 2 || !f[0].length()) return;

  if (f[1] == "OK" && n >= 3) handleAck(f[0], f[2]);
  else if (n >= 8 && isNumber(f[1])) handleData(f);
}

// =====================================================================
//  TERMINAL TESTOWY
// =====================================================================
static void printHelp() {
  Serial.println(F(
    "\n=== BRAMKA – komendy ===\n"
    "lista                          lista pacjentow\n"
    "kolor P1 R                     G zielony, Y zolty, R czerwony, K czarny\n"
    "dane P1 Jan Kowalski | wejscie B\n"
    "znajdz P1                      zawieszka piszczy i swieci\n"
    "stop P1                        przerwij szukanie\n"
    "kolejka                        komendy bez potwierdzenia\n"
    "raw tekst                      wyslij dowolny tekst\n"
    "pomoc\n"));
}

static void printList() {
  Serial.println(F("\nID   KOLOR     HR  SpO2  TEMP  WYN ALARM BAT  SPRAWDZIL  OSTATNIO        RSSI  DANE"));
  int cnt = 0;
  for (auto& p : pacjenci) {
    if (!p.used) continue;
    cnt++;
    Serial.printf("%-4s %-9s %3d  %3d  %4.1f  %3d  %3d  %3d  %-9s  %4lus %-9s %4d  %s / %s\n",
                  p.id.c_str(), nazwaKoloru(p.kolor), p.hr, p.spo2, p.temp, p.wynik,
                  p.alarm, p.bateria, p.sprawdzil.c_str(),
                  (unsigned long)((millis() - p.ostatnio) / 1000),
                  czyOnline(p) ? "" : "BRAK SYG.", p.rssi,
                  p.imie.length() ? p.imie.c_str() : "-",
                  p.miejsce.length() ? p.miejsce.c_str() : "-");
  }
  if (!cnt) Serial.println("(brak pacjentow – czekam na zawieszki)");
  Serial.println();
}

static void printQueue() {
  int cnt = 0;
  for (auto& c : kolejka) {
    if (!c.used) continue;
    cnt++;
    Serial.printf("  %s %s  proba %d/%d  \"%s\"\n", c.id.c_str(), c.typ.c_str(),
                  c.proby, CMD_MAX_TRIES, c.msg.c_str());
  }
  if (!cnt) Serial.println("  (kolejka pusta)");
}

static void handleSerial(String line) {
  line.trim();
  if (!line.length()) return;
  int sp = line.indexOf(' ');
  String cmd = (sp < 0) ? line : line.substring(0, sp);
  String rest = (sp < 0) ? String("") : line.substring(sp + 1);
  cmd.toLowerCase();
  rest.trim();

  int sp2 = rest.indexOf(' ');
  String id = (sp2 < 0) ? rest : rest.substring(0, sp2);
  String arg = (sp2 < 0) ? String("") : rest.substring(sp2 + 1);
  id.toUpperCase();
  arg.trim();

  if (cmd == "lista" || cmd == "l") printList();
  else if (cmd == "kolejka") printQueue();
  else if (cmd == "kolor") {
    arg.toUpperCase();
    if (id.length() && arg.length() == 1 && wyslijKolor(id, arg[0]))
      Serial.printf("-> %s kolor %s (czekam na potwierdzenie)\n", id.c_str(), nazwaKoloru(arg[0]));
    else Serial.println("uzycie: kolor P1 R   (G/Y/R/K)");
  }
  else if (cmd == "dane") {
    int bar = arg.indexOf('|');
    String imie = (bar < 0) ? arg : arg.substring(0, bar);
    String miejsce = (bar < 0) ? String("") : arg.substring(bar + 1);
    if (id.length() && imie.length() && wyslijDane(id, imie, miejsce))
      Serial.printf("-> %s dane (czekam na potwierdzenie)\n", id.c_str());
    else Serial.println("uzycie: dane P1 Jan Kowalski | wejscie B");
  }
  else if (cmd == "znajdz") {
    if (id.length() && wyslijZnajdz(id)) Serial.printf("-> znajdz %s\n", id.c_str());
  }
  else if (cmd == "stop") {
    if (id.length() && wyslijStop(id)) Serial.printf("-> stop %s\n", id.c_str());
  }
  else if (cmd == "raw") transmit(rest);
  else if (cmd == "pomoc" || cmd == "help") printHelp();
  else Serial.println("nieznana komenda – wpisz: pomoc");
}

// =====================================================================
//  START I PĘTLA
// =====================================================================
void begin() {
  Serial.println("\n=== BRAMKA LEKARZA ===");
  Serial.println(radioBegin() ? "Radio OK – nasluchuje"
                              : "BLAD: radio nie odpowiada – sprawdz kable, 3,3 V i antene!");
  printHelp();
}

void update() {
  static String serialBuf;
  while (Serial.available()) {
    char c = (char)Serial.read();
    if (c == '\n' || c == '\r') { handleSerial(serialBuf); serialBuf = ""; }
    else serialBuf += c;
  }

  String line;
  if (radioPoll(line)) handleRadio(line);

  processQueue();

  // jednorazowy komunikat o utracie / powrocie sygnału
  static uint32_t nextCheck = 0;
  static bool offline[MAX_PATIENTS] = {false};
  if (millis() >= nextCheck) {
    nextCheck = millis() + 5000;
    for (int i = 0; i < MAX_PATIENTS; i++) {
      Pacjent& p = pacjenci[i];
      if (!p.used || p.pakiety == 0) continue;
      bool off = !czyOnline(p);
      if (off && !offline[i]) Serial.printf("[BRAK SYGNALU] %s milczy > %d s\n", p.id.c_str(), NO_SIGNAL_MS / 1000);
      if (!off && offline[i]) Serial.printf("[WROCIL] %s\n", p.id.c_str());
      offline[i] = off;
    }
  }
}

}  // namespace lekarz
