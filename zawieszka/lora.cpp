// =====================================================================
//  lora_pacjent.cpp – logika zawieszki: radio, format wiadomości,
//  wysyłka pomiarów, alarmy, komendy z bramki, terminal testowy
//
//  Zawieszka -> bramka:  P3;92;95;36.6;2;0;80;L1
//                        (id;tetno;spo2;temp;wynik;alarm;bateria;sprawdzil)
//  Bramka -> zawieszka:  P3;KOLOR;R   P3;DANE;Jan Kowalski;wejscie B
//                        P3;ZNAJDZ    P3;STOP    P3;OK;POMIAR
//  Potwierdzenia:        P3;OK;KOLOR  P3;OK;DANE  P3;OK;ZNAJDZ  P3;OK;STOP
// =====================================================================
#include "lora_pacjent.h"
#include <Preferences.h>
#if defined(RADIO_RA02)
  #include <SPI.h>
  #include <LoRa.h>
#endif

#if defined(RADIO_RA02) == defined(RADIO_E220)
  #error "W lora_pacjent.h wybierz dokladnie jedno: RADIO_RA02 albo RADIO_E220"
#endif

#define MAX_MSG_LEN 180

namespace pacjent {

Stan stan;
void (*onKolor)(char) = nullptr;
void (*onDane)(const String&, const String&) = nullptr;
void (*onZnajdz)(bool) = nullptr;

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

// rozbija "a;b;c" na pola, zwraca ich liczbę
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
//  WYSYŁKA
// =====================================================================
static uint32_t nextSendAt = 0;
static uint32_t lastTxAt = 0;
static uint32_t intervalMs = SEND_INTERVAL_MS;
static bool urgentPending = false;
static uint8_t urgentTries = 0;
static uint32_t nextUrgentAt = 0;
static bool simOn = false;
static uint32_t nextSimAt = 0;
static Preferences prefs;

static void scheduleNext() {
  nextSendAt = millis() + intervalMs + (esp_random() % (SEND_JITTER_MS + 1));
}

static void transmit(const String& msg) {
  if (msg.length() == 0 || msg.length() > MAX_MSG_LEN) return;
  uint32_t since = millis() - lastTxAt;
  if (since < MIN_GAP_MS) delay(MIN_GAP_MS - since);
  bool ok = radioSend(msg);
  lastTxAt = millis();
  Serial.printf("[TX] %s%s\n", msg.c_str(), ok ? "" : "  (BLAD NADAWANIA)");
}

static void sendMeasurements() {
  String s = stan.id;
  s += ';'; s += stan.hr;
  s += ';'; s += stan.spo2;
  s += ';'; s += String(stan.temp, 1);
  s += ';'; s += stan.wynik;
  s += ';'; s += stan.alarm;
  s += ';'; s += stan.bateria;
  s += ';'; s += stan.sprawdzil;
  transmit(s);
  scheduleNext();
}

// od razu + powtarzanie, aż bramka odpowie P3;OK;POMIAR
static void sendUrgent() {
  urgentPending = true;
  urgentTries = 1;
  sendMeasurements();
  nextUrgentAt = millis() + URGENT_RETRY_MS;
}

static void sendAck(const String& what) {
  delay(50 + esp_random() % 250);   // chwila, żeby bramka zdążyła przejść na odbiór
  transmit(stan.id + ";OK;" + what);
}

// =====================================================================
//  API
// =====================================================================
void ustawPomiary(int hr, int spo2, float temp, int wynik, int bateria) {
  stan.hr = hr; stan.spo2 = spo2; stan.temp = temp; stan.wynik = wynik; stan.bateria = bateria;
}

void ustawAlarm(int poziom) {
  if (poziom == stan.alarm) return;
  stan.alarm = poziom;
  if (poziom > 0) {
    Serial.printf("[ALARM] poziom %d – wysylam od razu\n", poziom);
    sendUrgent();
  }
}

void sprawdzony(const String& kto) {
  stan.sprawdzil = clean(kto, 8);
  if (stan.szukany) {
    stan.szukany = false;
    if (onZnajdz) onZnajdz(false);
  }
  Serial.printf("[NFC] sprawdzony przez %s – wysylam od razu\n", stan.sprawdzil.c_str());
  sendUrgent();
}

void wyslijTeraz() { sendMeasurements(); }

// =====================================================================
//  ODBIÓR
// =====================================================================
static void handleRadio(const String& line) {
  String f[6];
  int n = split(line, f, 6);
  if (n < 2 || f[0] != stan.id) return;   // nie do nas
  Serial.printf("[RX %d dBm] %s\n", lastRssi, line.c_str());
  const String& cmd = f[1];

  if (cmd == "OK" && n >= 3 && f[2] == "POMIAR") {
    if (urgentPending) Serial.println("[OK] bramka potwierdzila");
    urgentPending = false;

  } else if (cmd == "KOLOR" && n >= 3 && f[2].length() == 1 &&
             (f[2][0] == 'G' || f[2][0] == 'Y' || f[2][0] == 'R' || f[2][0] == 'K')) {
    stan.kolor = f[2][0];
    Serial.printf("[KOMENDA] kolor -> %s\n", nazwaKoloru(stan.kolor));
    sendAck("KOLOR");
    if (onKolor) onKolor(stan.kolor);

  } else if (cmd == "DANE" && n >= 3) {
    stan.imie = f[2];
    stan.miejsce = (n >= 4) ? f[3] : String("");
    Serial.printf("[KOMENDA] dane -> %s, %s\n", stan.imie.c_str(), stan.miejsce.c_str());
    sendAck("DANE");
    if (onDane) onDane(stan.imie, stan.miejsce);

  } else if (cmd == "ZNAJDZ") {
    Serial.println("[KOMENDA] ZNAJDZ – lekarz szuka pacjenta!");
    sendAck("ZNAJDZ");
    if (!stan.szukany) {
      stan.szukany = true;
      if (onZnajdz) onZnajdz(true);
    }

  } else if (cmd == "STOP") {
    Serial.println("[KOMENDA] STOP szukania");
    sendAck("STOP");
    if (stan.szukany) {
      stan.szukany = false;
      if (onZnajdz) onZnajdz(false);
    }
  }
}

// =====================================================================
//  TERMINAL TESTOWY
// =====================================================================
static void printHelp() {
  Serial.println(F(
    "\n=== ZAWIESZKA – komendy ===\n"
    "stan                       pokaz stan\n"
    "hr 92 | spo2 95 | temp 36.6 | wynik 2 | bat 80\n"
    "alarm 0|1|3                1 pogorszenie, 3 popraw czujnik (wysyla od razu)\n"
    "nfc L1                     przylozony brelok L1 (wysyla od razu)\n"
    "wyslij                     wyslij pomiary teraz\n"
    "co 5                       wysylka co 5 s (test); 'co 20' normalnie\n"
    "sim on | sim off           symulowane pomiary\n"
    "id P3                      zmien ID (zapis w pamieci)\n"
    "raw tekst                  wyslij dowolny tekst\n"
    "pomoc\n"));
}

static void printState() {
  Serial.printf("\nID %s | kolor %s | %s, %s\n", stan.id.c_str(), nazwaKoloru(stan.kolor),
                stan.imie.length() ? stan.imie.c_str() : "(brak danych)", stan.miejsce.c_str());
  Serial.printf("HR %d  SpO2 %d  temp %.1f  wynik %d  alarm %d  bateria %d%%  sprawdzil %s\n",
                stan.hr, stan.spo2, stan.temp, stan.wynik, stan.alarm, stan.bateria,
                stan.sprawdzil.c_str());
  Serial.printf("szukany: %s | czeka na potwierdzenie: %s | wysylka co %lu s\n\n",
                stan.szukany ? "TAK" : "nie", urgentPending ? "TAK" : "nie",
                (unsigned long)(intervalMs / 1000));
}

static void handleSerial(String line) {
  line.trim();
  if (!line.length()) return;
  int sp = line.indexOf(' ');
  String cmd = (sp < 0) ? line : line.substring(0, sp);
  String arg = (sp < 0) ? String("") : line.substring(sp + 1);
  cmd.toLowerCase();
  arg.trim();

  if (cmd == "stan") printState();
  else if (cmd == "hr") stan.hr = arg.toInt();
  else if (cmd == "spo2") stan.spo2 = arg.toInt();
  else if (cmd == "temp") stan.temp = arg.toFloat();
  else if (cmd == "wynik") stan.wynik = arg.toInt();
  else if (cmd == "bat") stan.bateria = arg.toInt();
  else if (cmd == "alarm") ustawAlarm(arg.toInt());
  else if (cmd == "nfc") sprawdzony(arg.length() ? arg : String("L1"));
  else if (cmd == "wyslij") wyslijTeraz();
  else if (cmd == "co") {
    long s = arg.toInt();
    if (s < 2) s = 2;
    intervalMs = (uint32_t)s * 1000UL;
    scheduleNext();
    Serial.printf("wysylka co %ld s\n", s);
  }
  else if (cmd == "sim") { simOn = (arg == "on"); Serial.printf("symulacja %s\n", simOn ? "ON" : "OFF"); }
  else if (cmd == "id" && arg.length()) {
    stan.id = clean(arg, 8);
    prefs.putString("id", stan.id);
    Serial.printf("nowe ID: %s\n", stan.id.c_str());
  }
  else if (cmd == "raw") transmit(arg);
  else if (cmd == "pomoc" || cmd == "help") printHelp();
  else Serial.println("nieznana komenda – wpisz: pomoc");
}

static void simulate() {
  if (!simOn || millis() < nextSimAt) return;
  nextSimAt = millis() + 3000;
  stan.hr = 70 + esp_random() % 40;
  stan.spo2 = 93 + esp_random() % 6;
  stan.temp = 36.0f + (esp_random() % 20) / 10.0f;
  stan.wynik = (stan.hr > 100 ? 1 : 0) + (stan.spo2 < 95 ? 2 : 0);
  if (stan.bateria > 1) stan.bateria--;
}

// =====================================================================
//  START I PĘTLA
// =====================================================================
void begin() {
  prefs.begin("triage", false);
  stan.id = prefs.getString("id", PATIENT_DEFAULT_ID);
  Serial.printf("\n=== ZAWIESZKA %s ===\n", stan.id.c_str());
  Serial.println(radioBegin() ? "Radio OK"
                              : "BLAD: radio nie odpowiada – sprawdz kable, 3,3 V i antene!");
  printHelp();
  nextSendAt = millis() + 1000 + esp_random() % 3000;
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

  simulate();

  if (urgentPending && millis() >= nextUrgentAt) {
    if (urgentTries >= URGENT_MAX_TRIES) {
      Serial.println("[UWAGA] bramka nie potwierdzila – wracam do zwyklej wysylki");
      urgentPending = false;
    } else {
      urgentTries++;
      Serial.printf("[PONOWNIE %d/%d]\n", urgentTries, URGENT_MAX_TRIES);
      sendMeasurements();
      nextUrgentAt = millis() + URGENT_RETRY_MS;
    }
  }

  if (millis() >= nextSendAt) sendMeasurements();
}

}  // namespace pacjent
