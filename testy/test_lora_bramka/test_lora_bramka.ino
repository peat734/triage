// Test Ra-02 (SX1278) na bramce - te same piny i ustawienia co bramka i zawieszka v2.
// 1) czyta numer wersji ukladu po SPI (0x12 = Ra-02 podlaczony dobrze)
// 2) uruchamia radio
// 3) co 5 s nadaje "TRI;TEST;n" i wypisuje wszystko, co uslyszy
// Wgraj ten sam szkic na dwie plytki albo uruchom obok zawieszke v2.

#include <SPI.h>
#include <LoRa.h>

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

static constexpr uint8_t REJESTR_WERSJI = 0x42;
static constexpr uint8_t WERSJA_SX1278 = 0x12;
static constexpr unsigned long OKRES_NADAWANIA_MS = 5000;

static bool radioDziala = false;
static unsigned long ostatnieNadawanie = 0;
static int numer = 0;
static int odebrane = 0;

// odczyt rejestru bez biblioteki - pokazuje, czy SPI i zasilanie sa dobrze
static uint8_t czytajWersjeUkladu() {
  pinMode(PIN_LORA_RST, OUTPUT);
  digitalWrite(PIN_LORA_RST, LOW);
  delay(10);
  digitalWrite(PIN_LORA_RST, HIGH);
  delay(10);

  pinMode(PIN_LORA_NSS, OUTPUT);
  digitalWrite(PIN_LORA_NSS, HIGH);
  SPI.beginTransaction(SPISettings(1000000, MSBFIRST, SPI_MODE0));
  digitalWrite(PIN_LORA_NSS, LOW);
  SPI.transfer(REJESTR_WERSJI & 0x7F);
  uint8_t wersja = SPI.transfer(0x00);
  digitalWrite(PIN_LORA_NSS, HIGH);
  SPI.endTransaction();
  return wersja;
}

void setup() {
  Serial.begin(115200);
  delay(2000);
  Serial.println("\n=== TEST LORA BRAMKI (Ra-02) ===");
  Serial.printf("Piny: NSS %d, RST %d, DIO0 %d, SCK %d, MOSI %d, MISO %d\n",
                PIN_LORA_NSS, PIN_LORA_RST, PIN_LORA_DIO0, PIN_SPI_SCK, PIN_SPI_MOSI, PIN_SPI_MISO);

  SPI.begin(PIN_SPI_SCK, PIN_SPI_MISO, PIN_SPI_MOSI);

  uint8_t wersja = czytajWersjeUkladu();
  Serial.printf("[1/3] Wersja ukladu: 0x%02X  ", wersja);
  if (wersja == WERSJA_SX1278) {
    Serial.println("OK - Ra-02 odpowiada");
  } else if (wersja == 0x00 || wersja == 0xFF) {
    Serial.println("BLAD - brak odpowiedzi: sprawdz 3V3, GND, MISO (13), SCK (12), NSS (5)");
  } else {
    Serial.println("DZIWNA WARTOSC - luzny kabel albo zly modul");
  }

  LoRa.setSPI(SPI);
  LoRa.setPins(PIN_LORA_NSS, PIN_LORA_RST, PIN_LORA_DIO0);
  radioDziala = LoRa.begin(CZESTOTLIWOSC_HZ);
  if (!radioDziala) {
    Serial.println("[2/3] BLAD - LoRa.begin() nie ruszylo. Popraw kable i nacisnij RESET.");
    return;
  }
  LoRa.setSpreadingFactor(SPREADING_FACTOR);
  LoRa.setSignalBandwidth(SZEROKOSC_PASMA_HZ);
  LoRa.setCodingRate4(CODING_RATE);
  LoRa.setSyncWord(SYNC_WORD);
  LoRa.setTxPower(MOC_DBM);
  LoRa.enableCrc();
  Serial.println("[2/3] Radio OK: 434 MHz, SF9, 125 kHz, sync 0x3A, 10 dBm");
  Serial.println("[3/3] Nadaje co 5 s i nasluchuje. Druga plytka albo zawieszka v2 powinna byc widoczna jako [RX].");
}

void loop() {
  if (!radioDziala) return;

  int rozmiar = LoRa.parsePacket();
  if (rozmiar > 0) {
    String linia;
    while (LoRa.available()) linia += (char)LoRa.read();
    odebrane++;
    Serial.printf("[RX #%d] %s   (RSSI %d dBm, SNR %.1f dB)\n", odebrane, linia.c_str(), LoRa.packetRssi(), LoRa.packetSnr());
  }

  if (millis() - ostatnieNadawanie >= OKRES_NADAWANIA_MS) {
    ostatnieNadawanie = millis();
    numer++;
    String tekst = "TRI;TEST;" + String(numer);
    LoRa.beginPacket();
    LoRa.print(tekst);
    bool ok = LoRa.endPacket() == 1;
    Serial.printf("[TX] %s %s   (odebranych do tej pory: %d)\n", tekst.c_str(), ok ? "wyslane" : "BLAD NADAWANIA", odebrane);
  }
}
