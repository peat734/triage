# Triage – projekt na BEST Hacking League 2026 (kategoria Hardware)

Źródła wymagań (poza repo): `Triage_ustalenia_techniczne.pdf` (kto co robi, dane, piny, format) i `Triage_opis_projektu.pdf` (funkcje, zasady medyczne).
Przy sprzeczności **wygrywają ustalenia techniczne**, potem opis projektu.

## O projekcie

Triage to elektroniczna **zawieszka** dla rannych w zdarzeniu masowym (katastrofa, blackout, klęska żywiołowa).
Sama pilnuje tętna, saturacji i temperatury, a przy pogorszeniu alarmuje lekarza na tablecie przez radio LoRa,
bez internetu i bez zasilania z sieci.

Zadanie hackathonu: „Autonomiczny Węzeł Przetrwania”, czyli działanie off-grid (ogniwa, LoRa, własne Wi-Fi bramki).

**Termin: 6.12.2026, 12:00.** Liczy się działające demo, nie idealny kod.

## Zasady medyczne (nie łamać w kodzie ani w UI)

- Kolor segregacji (metoda START) **nadaje lekarz na tablecie**. Zawieszka go tylko pokazuje (LED-y + napis na e-papierze).
- Urządzenie **tylko mierzy i ostrzega**, nie podejmuje decyzji i samo nie zmienia koloru.
- Kolory: zielony, żółty, czerwony, czarny. **Przy kolorze czarnym alarm zawsze 0.**
- Mówimy „wynik **oparty na** NEWS2”, bo nie mierzymy oddechu, ciśnienia ani świadomości.
- To prototyp, nie certyfikowany sprzęt medyczny. Progi są ustawione na potrzeby demo.

## Zespół i podział

| Osoba | Odpowiada za | Pliki |
| --- | --- | --- |
| **O1** | MAX30102, TMP117, wynik ryzyka, alarm; **scala zawieszkę** | `zawieszka/czujniki.h/.cpp`, `zawieszka/zawieszka.ino` |
| **O2** | LoRa po obu stronach, potwierdzenia, komendy; **scala bramkę** | `zawieszka/lora.h/.cpp`, `bramka/lora.h/.cpp`, `bramka/bramka.ino` |
| **O3** | Wi-Fi „TRIAGE”, serwer, strona dla tabletu, OLED i buzzer bramki | `bramka/strona.h/.cpp`, `bramka/oled.h/.cpp`, `bramka/buzzer.h/.cpp` |
| **O4** | e-papier, RC522 i breloki, LED i buzzer | `zawieszka/ekran.h/.cpp`, `zawieszka/nfc.h/.cpp`, `zawieszka/ledbuzzer.h/.cpp` |

- Każdy pisze **w swojej parze plików `.h` + `.cpp`**. Nie zmieniamy cudzych plików bez uzgodnienia.
- Dane z czujników: **O2** składa z nich wiadomość LoRa, **O4** pokazuje je na e-papierze. Obaj czytają wspólne zmienne z `wspolne.h`.
- LED i buzzer steruje **O4**, O1 tylko ustawia alarm. Priorytet sygnału: **szukanie > alarm > popraw czujnik > kolor**.
- O1 dostaje z zewnątrz tylko kolor (przy czarnym alarm 0) i wyciszenie od breloka.

## Architektura

```
[Brelok NFC lekarza] → [RC522]
                          ↓
[MAX30102 palec] → [ZAWIESZKA ESP32-S3] ⇄ LoRa Ra-02 433 MHz ⇄ [BRAMKA ESP32-S3] → Wi-Fi „TRIAGE” → [Tablet lekarza]
[TMP117 pacha]   →   e-papier, LED, buzzer                         buzzer
```

- **Zawieszka** (`zawieszka/`): mierzy, liczy wynik ryzyka, decyduje o alarmie, pokazuje kartę pacjenta na e-papierze,
  steruje LED-ami i buzzerem, czyta breloki NFC, wysyła pomiary i wykonuje komendy z bramki.
  Ma **„oryginał”** danych swojego pacjenta (pomiary, kolor, imię, kto sprawdzał).
- **Bramka** (`bramka/`): stoi centralnie. Odbiera pomiary, trzyma **kopię** ostatnich danych wszystkich pacjentów,
  wysyła komendy do zawieszek, tworzy Wi-Fi i serwuje stronę dla tabletu, ma buzzer alarmowy.
  Gdy bramka padnie, nic nie ginie: zawieszki po jej powrocie znowu wysyłają dane.
- **Tablet:** tylko przeglądarka podłączona do Wi-Fi bramki. Internet nie jest potrzebny.
- 3 moduły LoRa = **2 zawieszki + bramka**.

## Środowisko: Arduino IDE

- **Arduino IDE (C++)**, pakiet płytek **„esp32” od Espressif**, płytka **ESP32S3 Dev Module**.
- Ustawienie **Tools → USB CDC On Boot: Enabled**, żeby działał Serial Monitor (przez gniazdo **USB** płytki).
- **Jeden folder = jeden program.** Nazwa folderu = nazwa pliku `.ino`. Pliki `.h`/`.cpp` z tego samego folderu kompilują się razem.
- Używamy **`.cpp`, nie `.c`** (w `.c` nie działają biblioteki Arduino).
- Szkic nie może dołączać plików z innego folderu, bo Arduino IDE kopiuje szkic do folderu tymczasowego. Testy w `testy/` są więc samodzielne.
- Wszyscy instalują **te same biblioteki** i ten sam pakiet płytek esp32. Kto dodaje nową bibliotekę, mówi o tym reszcie.

### Biblioteki (Library Manager)

| Kto | Biblioteki |
| --- | --- |
| O1 | SparkFun MAX3010x Pulse and Proximity Sensor Library, SparkFun TMP117 |
| O4 | GxEPD2, MFRC522 (miguelbalboa), Adafruit NeoPixel |
| O2 | LoRa (Sandeep Mistry) |
| O3 | wbudowane `WiFi.h` i `WebServer.h`; Adafruit SH110X (OLED 1,3" SH1106 na I²C: SDA 17, SCL 18, adres 0x3C) |

## Wspólne zmienne zawieszki (`zawieszka/wspolne.h`)

Definicje (z wartościami startowymi) są w `zawieszka.ino`, w `wspolne.h` tylko `extern` i wszystkie piny.

| Zmienna | Typ | Zapisuje | Znaczenie |
| --- | --- | --- | --- |
| `tetno` | `int` | O1 | -1 = brak odczytu |
| `spo2` | `int` | O1 | -1 = brak odczytu |
| `temperatura` | `float` | O1 | `NAN` = brak odczytu (sprawdzać `isnan()`) |
| `wynik` | `int` | O1 | wynik ryzyka, -1 = brak |
| `kodAlarmu` | `int` | O1 | 0 brak, 1 pogorszenie, 3 popraw czujnik |
| `stanTemp` | `int` | O1 | 0 pomiar…, 1 ok, 2 popraw czujnik temp. |
| `nowyAlarm` | `bool` | O1 → O2 | O1 ustawia `true`, O2 po wysłaniu ustawia `false` |
| `kolor` | `char` | O2 (z LoRa) | `'G'`, `'Y'`, `'R'`, `'K'`; `'-'` = jeszcze nie nadany |
| `wyciszenieDo` | `unsigned long` | O4 (brelok) | `millis()` końca wyciszenia |
| `wynikPrzyWyciszeniu` | `int` | O4 (brelok) | wynik w chwili przyłożenia breloka |
| `szukanie` | `bool` | O2 (`ZNAJDZ`), O4 (brelok kasuje) | komenda „znajdź” |
| `sprawdzil` | `String` | O4 (brelok) | np. `"L1"` |
| `imie`, `miejsce` | `String` | O2 (z LoRa) | dane od lekarza |

⚠️ **`kodAlarmu`, a nie `alarm`** (jak w PDF): na ESP32 nazwa `alarm` zderza się z systemową funkcją `alarm()` z `unistd.h` i kod się nie kompiluje.

Brak odczytu: **-1** w kodzie (temperatura: **NAN**), **„-”** w wiadomości.

## Główna pętla zawieszki (`zawieszka.ino`)

```cpp
void loop() {
  czujnikiOdczyt();
  nfcSprawdz();
  loraObsluga();
  ledBuzzerObsluga();
  ekranObsluga();
}
```

- `czujnikiOdczyt()` (O1): co 1 s tętno, SpO₂, wynik, alarm; temperatura co 5 s.
- `nfcSprawdz()` (O4): czy przyłożono brelok.
- `loraObsluga()` (O2): wysyłka co 15–30 s z losowym przesunięciem, alarm od razu, odbiór komend.
- `ledBuzzerObsluga()` (O4): diody i dźwięk według stanu.
- `ekranObsluga()` (O4): e-papier przy zmianie albo co 3 min.
- Każda funkcja robi swoje szybko i wraca. **Żadnego `delay()`, tylko `millis()`.**
- W `setup()` każdy moduł ma swoją funkcję `...Start()`. `SPI.begin(SCK, MISO, MOSI)` jest raz w `setup()`, bo SPI dzielą LoRa, RC522 i e-papier. `Wire.begin()` i `Wire1.begin()` są w `czujnikiStart()`: każdy czujnik ma własną magistralę I²C, żeby uszkodzony kabel do palca nie wyłączał temperatury.

## Piny zawieszki (ESP32-S3) – propozycja z ustaleń, w kodzie w `wspolne.h`

| Kto | Co | Piny |
| --- | --- | --- |
| O1 | I²C `Wire`: TMP117 (adres **0x49**, pacha) | SDA 8, SCL 9 |
| O1 | I²C `Wire1`: MAX30102 (0x57, palec) | SDA 17, SCL 18 |
| O2 | Ra-02 SX1278 (SPI, **tylko 3,3 V!**) | NSS (CS) 5, RST 6, DIO0 7 |
| O4 | SPI wspólne | SCK 12, MOSI 11, MISO 13 |
| O4 | E-papier | CS 10, DC 14, RST 42, BUSY 41 |
| O4 | RC522 | CS 15, RST 16 |
| O4 | LED WS2812 | 4 |
| O4 | Buzzer | 2 |
| O4 | Napięcie baterii (dzielnik 100k/100k) | 1 |

⚠️ Unikać: 0, 3, 45, 46 (piny startowe), 19 i 20 (USB), 35–37 (pamięć w wersji N8R8), 48 (często dioda RGB).

`wspolne.h` ma drugi zestaw pinów (`#else`) dla zwykłego **ESP32-DevKit (WROOM-32)**, na którym O1 testuje czujniki.
Wybiera się sam według płytki ustawionej w Arduino IDE. ⚠️ Na WROOM-32 **nigdy pinów 6–11** (pamięć flash, płytka resetuje się w kółko) ani 1 i 3 (port szeregowy).

## LoRa Ra-02 SX1278 (433 MHz, SPI)

Ustawienia **identyczne we wszystkich modułach**:

```cpp
LoRa.setPins(5, 6, 7);
LoRa.begin(434E6);
LoRa.setSpreadingFactor(9);
LoRa.setSignalBandwidth(125E3);
LoRa.setCodingRate4(5);
LoRa.setSyncWord(0x3A);
LoRa.setTxPower(10);
LoRa.enableCrc();
```

- 434,0 MHz to środek pasma 433,05–434,79 MHz. **Nie używać `433E6`**, bo wychodzi poza dozwolone pasmo.
- Sync word `0x3A` (nie domyślne `0x12`), bo inne drużyny też używają SX1278.
- Moc 10 dBm = limit 10 mW w paśmie 433 MHz.
- ⚠️ **Antena zawsze podłączona przed nadawaniem.** ⚠️ **Zasilanie tylko z 3V3, nigdy z 5 V.**
- Wszystkie zawieszki słyszą wszystko, każda reaguje tylko na swoje ID (`ID_ZAWIESZKI` w `wspolne.h`).

## Format wiadomości

Każda wiadomość zaczyna się od **`TRI;`**. Wiadomości bez tego prefiksu (inne drużyny) ignorujemy.

```
Zawieszka → bramka:  TRI;id;nr;tetno;spo2;temp;wynik;alarm;bateria;sprawdzil
                     TRI;P3;57;92;95;36.6;2;0;80;L1

Bramka → zawieszka:  TRI;P3;ACK;57
                     TRI;P3;KOLOR;R
                     TRI;P3;DANE;Jan Kowalski;przy wejściu B
                     TRI;P3;ZNAJDZ
```

- `nr`: numer wiadomości. Bramka potwierdza alarm przez `ACK` z tym numerem.
- Kolory: `G` zielony, `Y` żółty, `R` czerwony, `K` czarny. Brak wartości: `-`.
- `alarm`: `0` brak, `1` pogorszenie, `3` popraw czujnik.

### Wysyłka i potwierdzenia

- Zwykła wysyłka co **15–30 s z losowym przesunięciem**.
- **Alarm od razu:** O1 ustawia `nowyAlarm = true`, O2 wysyła natychmiast i ustawia z powrotem `false`.
- Bez potwierdzenia alarmu O2 powtarza go **co 3 s, maks. 10 razy**.
- Przyłożenie breloka też wysyłamy od razu (z opisu projektu).

## Wynik ryzyka (uproszczony NEWS2, progi demo)

| Parametr | 3 pkt | 2 pkt | 1 pkt | 0 pkt | 1 pkt | 2 pkt | 3 pkt |
| --- | --- | --- | --- | --- | --- | --- | --- |
| SpO₂ (%) | ≤91 | 92–93 | 94–95 | ≥96 | – | – | – |
| Tętno (/min) | ≤40 | – | 41–50 | 51–90 | 91–110 | 111–130 | ≥131 |
| Temperatura (°C) | ≤35,0 | – | 35,1–36,0 | 36,1–38,0 | 38,1–39,0 | ≥39,1 | – |

- **Alarm (1):** suma ≥ 5 **albo** 3 pkt z jednego parametru **albo** spadek SpO₂ o 5 pkt w kilka minut.
- **Zsunięty klips** (MAX30102 nie widzi palca) → alarm 3 „popraw czujnik”: łagodniejszy sygnał, nie alarm medyczny.
- **Temperatura na starcie:** „pomiar…” (`stanTemp = 0`) i bez wpływu na wynik, dopóki przez 60 s zmienia się o więcej niż 0,1 °C (maks. 10 min).
- **Temperatura < 30 °C** → „popraw czujnik temp.” (`stanTemp = 2`): czujnik wypadł spod pachy.
- **Tryb demo:** `TRYB_DEMO 1` w `wspolne.h` → temperatura ustala się w ok. 30 s.
- Przy kolorze czarnym alarm zawsze 0.

## Zawieszka: zachowanie

- **Alarm:** piszczy i miga, wysyła alarm od razu.
- **Znajdź (komenda `ZNAJDZ`):** głośno piszczy i błyska LED-ami, aż ktoś przyłoży brelok.
- **Brelok NFC** (`nfc.cpp`, gotowe): przyłożenie = „sprawdziłem tego pacjenta”. Ustawia `sprawdzil`,
  `wyciszenieDo = millis() + 5 min`, `wynikPrzyWyciszeniu = wynik`, `szukanie = false`.
  Działają **tylko breloki z listy `BRELOKI` w `nfc.cpp`** (UID → ID lekarza, np. L1). Nieznany brelok tylko wypisuje UID w Serial Monitorze.
  Na breloku nie zapisujemy danych, czytamy tylko jego UID.
- **Pogorszenie przerywa wyciszenie:** wynik wzrósł o ≥ 2 pkt od przyłożenia breloka albo parametr nowo ma 3 pkt (O1).
- **E-papier:** numer zawieszki, imię i nazwisko (albo „NN”), kolor **słowami** na czarnym pasku, tętno, SpO₂, temperatura,
  wynik i stan słownie, kto i kiedy sprawdził, „stan na 12:52”, bateria.
  Stany specjalne: „POMIAR…”, „ALARM: SPRAWDŹ”, „SZUKANY PRZEZ LEKARZA”, „POPRAW CZUJNIK”; przy czarnym tylko numer, imię i „CZARNY”.
  Odświeżanie przy zmianie albo co 3 min.

```
┌──────────────────────────────────────────────┐
│ P3  Jan Kowalski                    ▮▮▮▯ 80% │
│ ████████  ŻÓŁTY  ████████                    │
│ HR 92    SpO₂ 95%    36,6°C                  │
│ Wynik: 2 · stabilny                          │
│ Sprawdzony: L1 12:40 · Stan na 12:52         │
└──────────────────────────────────────────────┘
```

## LED i buzzer (`ledbuzzer.cpp`, O4)

Wygrywa pierwszy pasujący wiersz (priorytet z ustaleń: szukanie > alarm > popraw czujnik > kolor).

| Stan | Kiedy | LED | Buzzer |
| --- | --- | --- | --- |
| Szukanie | `szukanie == true` (komenda `ZNAJDZ`), do przyłożenia breloka | stroboskop: pół listwy czerwone, pół niebieskie, zamiana co 100 ms | pisk co 100 ms bez przerwy |
| Czarny | `kolor == 'K'` (zawsze cisza, nawet przy alarmie) | stały ciemny fiolet | cisza |
| Alarm | `kodAlarmu == 1` i brak wyciszenia brelokiem | mocne czerwone błyski | 3 szybkie piski co 1 s |
| Popraw czujnik | `kodAlarmu == 3` (klips) albo `stanTemp == 2` (temperatura) | niebieskie miganie co 0,5 s | krótki pisk co 3 s (brelok go wycisza) |
| Kolor segregacji | w pozostałych przypadkach, też przy wyciszonym alarmie | stały przygaszony: zielony / żółty / czerwony; `'-'` = zgaszone | cisza |

- Z ustaleń i opisu: priorytet, przy czarnym brak alarmu, wyciszenie brelokiem na 5 min, szukanie do przyłożenia breloka, łagodniejszy sygnał przy „popraw czujnik”.
- Decyzja O4: konkretne wzory, kolory i czasy, fiolet dla czarnego, reakcja na `stanTemp == 2`, wyciszony alarm pokazuje zwykły kolor.
- Buzzer: moduł aktywny SENV0005, włącza się stanem **LOW**, VCC z **3V3**. LED WS2812: DIN → GPIO4, zasilanie 5V.

## Bramka i tablet

- Bramka tworzy Wi-Fi **„TRIAGE”** (Access Point). Tablet otwiera `http://192.168.4.1`.
- Lista pacjentów **od najwyższego wyniku ryzyka**, alarmy na czerwono z dźwiękiem.
- Przy pacjencie: pomiary, kolor, miejsce, „ostatnio sprawdzony: L1, 3 min temu”, „brak sygnału” po ponad 60 s ciszy.
- Akcje: ustaw kolor, wpisz dane pacjenta (imię i nazwisko albo „NN”, miejsce), znajdź pacjenta.
- Przycisk „Start monitoringu” na początku, bo przeglądarka nie odtworzy dźwięku bez kliknięcia.
- Strona sama się odświeża (np. `fetch` co 1–2 s). Bez powiadomień push (wymagają internetu).
- Bramka stoi centralnie i wyżej, z dala od metalu, antena LoRa pionowo. Przed demo test zasięgu Wi-Fi.

## Zasilanie zawieszki

- Ogniwo 18650 → koszyk → TP4056 → Step-Up **5 V** → pin 5V ESP32-S3. **Ra-02 tylko z 3V3 płytki.**
- ⚠️ **Nigdy ogniwa bezpośrednio do pinu 3V3** (4,2 V może uszkodzić ESP32).
- ⚠️ **Przetwornicę ustawić potencjometrem na 5 V przed podłączeniem ESP32.**
- Jeśli TP4056 ma OUT+/OUT−, zasilanie bierzemy z nich (ochrona przed rozładowaniem).
- Napięcie baterii: dzielnik 100k/100k na GPIO1.

## Ryzyka techniczne

- GY-MAX30102 bywa z rezystorami podciągającymi do 1,8 V i ESP32 go nie widzi → skaner I²C; brak 0x57 = zewnętrzne rezystory do 3,3 V.
- Długie kable I²C (palec, pacha) → **I²C 100 kHz**, skręcone przewody, rezystory 2,2–4,7 kΩ, kable do ok. 60 cm.
- MAX30102 na długim kablu to największe ryzyko, testujemy go jako pierwszy.

## Do decyzji zespołu

- Symulacja pogorszenia na scenie (SpO₂ spada w ok. 20 s); jury mówimy, że to symulacja.
- Bramka: OLED (liczba pacjentów, alarmy, przeglądanie pacjentów przyciskami ▲ GPIO15, ▼ GPIO16, start GPIO21, do GND) i aktywny buzzer na GPIO4 (alarm: podwójny pisk co 1,6 s; popraw czujnik: krótki pisk co 5 s) robi O3.
- Obudowa (druk 3D): wymiary, kto projektuje.
- Lista breloków: ile i jakie ID (L1, L2…).
- **Akcelerometr: nie w podstawowym planie.** Tylko jeśli po 2:00 zostanie czas.

## Do oddania (do 6.12, 12:00)

- Prezentacja (link) i dokumentacja techniczna mailem, tytuł `[BHL][HW][Nazwa drużyny]`.
- Pitch: 8 min prezentacji + 5 min pytań. Punktacja: pomysłowość 30%, związek z tematem 20%, praktyczność 20%, design 20%, kompletność 10%.

## Jak pracować z kodem (wskazówki dla Claude)

- Zespół to studenci IoT: znają podstawy Arduino/ESP i Pythona, dopiero się uczą. Tłumacz prosto i krok po kroku.
- Trzymaj się podziału z ustaleń: moduł = para `nazwa.h` + `nazwa.cpp` z funkcjami `nazwaStart()` i `nazwaObsluga()`/`nazwaSprawdz()`/`nazwaOdczyt()`, wymiana danych przez zmienne z `wspolne.h`. Pomocnicze funkcje i stałe w `.cpp` jako `static`.
- Zmieniaj tylko pliki osoby, dla której pracujesz. Zmiany w `wspolne.h` i `zawieszka.ino` uzgadnia cały zespół (scala O1).
- **Bez komentarzy w kodzie.** Kod ma się tłumaczyć sam: nazwy funkcji, zmiennych i komunikaty po polsku bez ogonków, numery rejestrów i czasy jako nazwane stałe (`constexpr`). Wyjaśnienia dawaj w czacie.
- Kod czytelny i wydajny. Struktura folderów: `README.md`.
- **Żadnego `delay()` w kodzie zawieszki i bramki**, tylko `millis()`. W samodzielnych testach w `testy/` `delay()` wolno.
- Po każdej zmianie kod musi się kompilować dla płytki ESP32S3 Dev Module (z USB CDC On Boot: Enabled).
- Nową część najpierw sprawdzamy samodzielnym szkicem w `testy/test_<nazwa>/test_<nazwa>.ino`.
- Przy każdej zmianie podaj, co podłączyć do których pinów i jak sprawdzić, że działa (co ma się pojawić w Serial Monitorze).
- Nie dodawaj nowych części ani bibliotek spoza listy bez pytania.
- Wolimy prosty, czytelny kod niż sprytny. Bez skomplikowanej architektury.
- Gdy coś nie działa, najpierw podejrzewaj okablowanie, zasilanie (Ra-02 tylko 3,3 V!), adresy I²C i piny SPI.

## Status

- [ ] LoRa Ra-02: komunikacja zawieszka ⇄ bramka (O2)
- [ ] MAX30102: tętno i SpO₂ (O1)
- [ ] TMP117: temperatura (O1)
- [ ] Wynik ryzyka i alarmy (O1)
- [ ] LED i buzzer (O4)
- [x] NFC: `nfc.cpp` gotowe i kompiluje się; lista `BRELOKI` do uzupełnienia UID-ami (O4)
- [ ] E-papier (O4)
- [ ] Bramka: odbiór, pamięć pacjentów, potwierdzenia (O2)
- [ ] Strona na tablet (O3)
- [ ] Zasilanie z ogniwa
- [ ] Obudowa, demo, wideo
