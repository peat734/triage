# O1: czujniki i alarmy – dziennik pracy

Zakres O1: MAX30102 (tętno, SpO₂), TMP117 (temperatura), wynik ryzyka oparty na NEWS2, alarmy, scalanie kodu zawieszki.
Plik do bieżącego sprawozdania i do dokumentacji technicznej (składa O5).

## Dla zespołu: jak podłączyć i jak korzystać z danych O1

### Podłączenie na zawieszce (ESP32-S3)

| Czujnik | VCC | GND | SDA | SCL | Adres |
| --- | --- | --- | --- | --- | --- |
| TMP117 (pod pachą) | 3V3 | GND | GPIO8 | GPIO9 | 0x49 |
| GY-MAX30102 (klips na palec) | VIN → 3V3 | GND | GPIO17 | GPIO18 | 0x57 |

- 3V3 i GND rozgałęzić do obu czujników. **Nigdy 5 V** do czujników (SDA/SCL ESP32 znoszą tylko 3,3 V).
- MAX30102: INT, RD, IRD zostają niepodłączone.
- Kable do palca i pachy: skręcone przewody, do ok. 60 cm.
- Sprawdzenie kabli: `testy/Czujniki/test_skaner_i2c` (zmienić piny na górze szkicu na 8/9 i 17/18).

### Co robi kod O1

W `zawieszka.ino`: `czujnikiStart()` w `setup()`, `czujnikiOdczyt()` w `loop()`. Nic więcej nie trzeba wywoływać.

**Zmienne, które O1 zapisuje (tylko czytać):**

| Zmienna | Wartości | Kto czyta |
| --- | --- | --- |
| `tetno` | /min, `-1` = brak | O2 (LoRa), O4 (ekran) |
| `spo2` | %, `-1` = brak | O2, O4 |
| `temperatura` | °C, `NAN` = brak (sprawdzać `isnan()`) | O2, O4 |
| `stanTemp` | `0` „POMIAR…”, `1` OK, `2` „POPRAW CZUJNIK TEMP.” | O4 |
| `wynik` | suma punktów, `-1` = brak | O2, O4 |
| `kodAlarmu` | `0` brak, `1` pogorszenie (ALARM: SPRAWDŹ), `3` popraw czujnik | O2, O4 (LED, buzzer, ekran) |
| `nowyAlarm` | `true` = właśnie pojawił się alarm 1 lub 3 | **O2**: wyślij od razu i ustaw `false` |

Wszystko aktualizowane co 1 s, temperatura co 5 s.

**Zmienne, które O1 czyta (ustawiają inni):**

| Zmienna | Kto ustawia | Co robi O1 |
| --- | --- | --- |
| `kolor` | O2 (komenda `KOLOR`) | `'K'` (czarny) → `kodAlarmu` zawsze 0 |
| `wyciszenieDo`, `wynikPrzyWyciszeniu` | O4 (brelok) | wycisza tylko dźwięk (robi to O4), `kodAlarmu` się nie zmienia; gdy wynik wzrośnie o ≥ 2 pkt albo parametr nowo ma 3 pkt, O1 ustawia `wyciszenieDo = 0` i od razu wysyła alarm |

### Ważne dla O4 (e-papier)

MAX30102 trzyma w swojej pamięci tylko ok. **0,3 s** próbek. Jeśli `loop()` stanie na dłużej (np. pełne odświeżenie
e-papieru trwa 2–4 s), próbki przepadną i tętno pojawi się dopiero kilka sekund później. Odświeżać e-papier rzadko
(przy zmianie albo co 3 min) i jeśli się da, częściowo (`display(true)` / partial update w GxEPD2).

### Test na płytce bez reszty zawieszki

Serial Monitor (115200) co sekundę:
```
[czujniki] HR=72 SpO2=99 T=36.40(ok) IR=110000 palec=1 wynik=0 alarm=0
```
Wyłączenie tych linii: `WYPISUJ_STAN = false` w `czujniki.cpp`.

## Stan

| Etap | Stan | Dowód |
| --- | --- | --- |
| Skaner I²C, oba czujniki widoczne | ✅ | 0x49 (TMP117), 0x57 (MAX30102) |
| TMP117: odczyt temperatury | ✅ | 24,0 °C w pokoju, rośnie po dotyku |
| MAX30102: sygnał i SpO₂ | ✅ | IR ok. 110 000 z palcem, 700 bez; SpO₂ 98–100 % |
| MAX30102: tętno | ✅ | licznik uderzeń 60–76/min, ręcznie ok. 68/min |
| Wynik ryzyka i alarmy (logika) | ✅ | `testy/Czujniki/test_wynik`: 74/74 testów OK |
| Ustalanie temperatury („POMIAR…”) | ✅ | przejście POPRAW → POMIAR przy 30 °C |
| `zawieszka/czujniki.cpp` | 🟡 napisany, kompiluje się (S3 i ESP32), czeka na test na płytce | |
| Wyciszenie brelokiem, trend SpO₂ w pętli | 🟡 w `czujniki.cpp`, logika sprawdzona w `test_wynik` | |
| Długie kable (palec, pacha) | ⏳ | |

## Sprzęt testowy i podłączenie

Testy O1 robione na **ESP32-DevKit (ESP-WROOM-32, 30 pinów, CP2102)**, płytka w Arduino IDE: „ESP32 Dev Module”.
Docelowa zawieszka to ESP32-S3; tam inne piny (w `zawieszka/wspolne.h`).

| Czujnik | Zasilanie | SDA | SCL | Adres | Magistrala |
| --- | --- | --- | --- | --- | --- |
| TMP117 | 3V3, GND | GPIO21 | GPIO22 | **0x49** | `Wire` |
| GY-MAX30102 | VIN → 3V3, GND | GPIO5 | GPIO18 | 0x57 | `Wire1` |

- INT, RD, IRD na MAX30102 niepodłączone (czujnik odpytywany przez I²C).
- Dwie osobne magistrale I²C, bo ESP32 ma jeden pin 3V3, a testy szły bez płytki stykowej.
- I²C 100 kHz (pod docelowe długie kable).

## Testy i wyniki

### 1. Skaner I²C

```
Znaleziono: 0x49
```
Wniosek: **TMP117 na tym module ma adres 0x49, nie 0x48** jak w ustaleniach. Pin ADD0 modułu jest połączony z VCC
(GND → 0x48, VCC → 0x49, SDA → 0x4A, SCL → 0x4B). Nie koliduje z MAX30102 (0x57).

### 2. Oba czujniki razem (`test_oba`)

Bez palca `IR ≈ 1 200`, z palcem `IR ≈ 220 000–237 000`. Temperatura 24,0–24,3 °C.
Problemy i poprawki:

| Objaw | Przyczyna | Poprawka |
| --- | --- | --- |
| IR blisko maksimum (262 143) | za jasne diody (60) | jasność `0x1F` |
| tętno z licznika uderzeń 44 zamiast ok. 88 | 25 próbek/s to za mało dla `checkForBeat` | 100 próbek/s do tętna, uśrednianie po 4 do SpO₂ (25/s) |
| SpO₂ 80 % w pierwszych sekundach | przyłożenie palca zaburza sygnał | pomijanie pierwszych 2 s po wykryciu palca |
| `-999`, `(?)` | algorytm Maxim zgłasza niepewny wynik | pokazujemy tylko ostatni pewny wynik |

**Po poprawce** (kilka przyłożeń palca, kilka minut):

| | Wynik | Ocena |
| --- | --- | --- |
| IR z palcem / bez | ok. 110 000–116 000 / ok. 700 | dobry zapas do maksimum |
| tętno z licznika uderzeń | 60–67, w innej serii 69–76 | **ręcznie: 17 uderzeń / 15 s ≈ 68/min**, błąd ok. 10 % |
| tętno z algorytmu Maxim | skacze 46–166 | odrzucone |
| SpO₂ (Maxim) | 98–100, pojedyncze 68, 78, 91 tuż po przyłożeniu | pojedyncze skoki usuwa mediana z 5 wyników |
| zdjęcie / przyłożenie palca | od razu „brak palca”, wyniki po 4–8 s | działa |

Decyzja: **tętno z licznika uderzeń** (`checkForBeat`, średnia z 4 uderzeń, odrzucanie uderzeń odstających o > 40 %),
**SpO₂ z algorytmu Maxim** (mediana z 5 ostatnich poprawnych wyników, tylko 70–100 %).

### 3. Wynik ryzyka i alarmy (`testy/Czujniki/test_wynik`)

Sama logika, bez czujników, na wpisanych liczbach. **74/74 OK.** Sprawdzane:

- granice tabeli NEWS2 dla każdego parametru (np. SpO₂ 91 → 3 pkt, 92 → 2 pkt; tętno 130 → 2, 131 → 3; temp. 36,0 → 1, 36,1 → 0),
- alarm z sumy (115 / 93 / 38,5 → 5 pkt → alarm 1) i z jednego parametru (SpO₂ 90 → alarm 1),
- temperatura w trakcie ustalania nie wpływa na wynik, wypadnięty czujnik → alarm 3,
- zsunięty klips → alarm 3, ale hipotermia ma pierwszeństwo (alarm 1),
- kolor czarny → zawsze alarm 0,
- spadek SpO₂ o 5 pkt → alarm 1 nawet przy niskim wyniku,
- wyciszenie brelokiem: cisza przy tym samym stanie i przy +1 pkt, alarm wraca przy +2 pkt albo nowych 3 pkt w parametrze.
- Zmiana (wycisza się tylko dźwięk): przy wyciszeniu `kodAlarmu` zostaje 1 albo 3, test sprawdza osobno „koniec wyciszenia”. Po zmianie test się kompiluje, wynik na płytce do sprawdzenia.

### 4. Ustalanie temperatury (tryb demo)

```
temp=28.71  stanTemp=2 POPRAW CZUJNIK TEMP.
temp=30.71  stanTemp=0 POMIAR...  (bez zmian od 0 s, pomiar trwa 0 s)
temp=31.16  stanTemp=0 POMIAR...  (bez zmian od 0 s, pomiar trwa 15 s)
temp=31.61  stanTemp=0 POMIAR...  (bez zmian od 0 s, pomiar trwa 25 s)
```
Czujnik ogrzewany w dłoni: poniżej 30 °C „popraw czujnik”, powyżej 30 °C start pomiaru, temperatura cały czas rośnie,
więc stan zostaje „POMIAR…”. Po 30 s (limit w trybie demo) stan przechodzi w OK.

### 5. Cała zawieszka na ESP32-DevKit: pętla resetów

Po wgraniu `zawieszka.ino` na ESP32-WROOM-32 płytka resetowała się w kółko (`rst:0x8 (TG1WDT_SYS_RESET)`), nic nie wypisując.
Przyczyna: piny z `wspolne.h` są dla ESP32-S3, a `SPI.begin(12, 13, 11)` ustawia pin 11, który na WROOM-32 obsługuje
pamięć flash (piny 6–11). Procesor traci dostęp do własnego programu i watchdog go resetuje.
Poprawka: w `wspolne.h` osobny zestaw pinów dla zwykłego ESP32 (`#if CONFIG_IDF_TARGET_ESP32S3 … #else …`),
bez pinów 6–11 i bez pinu 1 (TX portu szeregowego). Piny ESP32-S3 bez zmian.

Po poprawce zawieszka startuje. Bez palca, TMP117 na stole:
```
[czujniki] HR=-1 SpO2=-1 T=24.68(popraw) IR=611 palec=0 wynik=-1 alarm=0 (za chwile alarm=3)
[czujniki] HR=-1 SpO2=-1 T=24.68(popraw) IR=595 palec=0 wynik=-1 alarm=3
```
Alarm 3 („popraw czujnik”) pojawia się po 5 s potwierdzenia, zgodnie z założeniem.

Z palcem: SpO₂ 99–100 po ok. 6 s, ale **tętno przez 16 s `-1`**. Prawdopodobna przyczyna: w pełnej zawieszce `nfcSprawdz()`
przy niepodłączonym RC522 blokuje pętlę na ok. 40 ms co 200 ms, próbki przychodzą paczkami, a czas uderzenia był liczony
z `millis()`. Poprawka: czas uderzenia liczony z numeru próbki (100 próbek/s = 10 ms na próbkę). Do sprawdzenia na płytce.

## Jak działa `zawieszka/czujniki.cpp`

- `czujnikiStart()`: uruchamia `Wire` (TMP117) i `Wire1` (MAX30102), wykrywa czujniki.
- `czujnikiOdczyt()` w każdym obiegu `loop()`: odbiera próbki z MAX30102 (100/s), co 5 s czyta temperaturę,
  co 1 s liczy wynik i alarm i zapisuje `tetno`, `spo2`, `temperatura`, `stanTemp`, `wynik`, `kodAlarmu`, `nowyAlarm`.
- **Alarm musi trwać 5 s**, zanim zostanie zgłoszony (`kodAlarmu` i `nowyAlarm = true`). Chwilowe skoki pomiaru nie alarmują.
  Powrót do braku alarmu jest natychmiastowy.
- **Odłączony czujnik:** brak próbek z MAX30102 przez 1 s → traktowany jak zsunięty klips; brak temperatury przez 15 s →
  „popraw czujnik temp.”. Co 5 s próba ponownego wykrycia, więc po podłączeniu kabla czujnik wraca sam.
- **Wyciszenie:** gdy O4 zmieni `wyciszenieDo`, zapamiętujemy punkty z tej chwili, żeby wykryć „nowe 3 pkt”.
- **Trend SpO₂:** zapis co 10 s, 18 wpisów = 3 min; spadek o 5 pkt względem najwyższej wartości z okna → alarm.
- Co sekundę linia `[czujniki] HR=.. SpO2=.. T=.. wynik=.. alarm=..` w Serial Monitorze.
- Piny I²C dobierają się same: na ESP32-S3 8/9 i 17/18, na ESP32-DevKit 21/22 i 5/18 (`wspolne.h`).

## Decyzje O1 (doprecyzowanie ustaleń)

| Temat | Decyzja |
| --- | --- |
| Brak odczytu parametru | 0 pkt; gdy brak wszystkich pomiarów, `wynik = -1` |
| Alarm 1 i 3 naraz | wygrywa 1 (pogorszenie) |
| Wyciszenie brelokiem | wycisza **tylko dźwięk** (uzgodnione z O4): `kodAlarmu` zostaje, e-papier i tablet dalej pokazują alarm. Pogorszenie: O1 zeruje `wyciszenieDo` i od razu wysyła alarm (`nowyAlarm = true`) |
| „Spadek SpO₂ w kilka minut” | 5 pkt w oknie 3 min |
| Temperatura ustalona | zmiana < 0,1 °C przez 60 s albo po 10 min (demo: 15 s albo 30 s) |
| Temperatura < 30 °C | `stanTemp = 2`, po powrocie powyżej 30 °C pomiar od nowa |
| Częstotliwość | tętno, SpO₂, wynik, alarm co 1 s; temperatura co 5 s |
| Potwierdzenie alarmu | stan musi trwać 5 s, zanim `kodAlarmu` się zmieni (mniej fałszywych alarmów) |
| `nowyAlarm` | `true` przy każdej zmianie na alarm 1 lub 3 (także 1 → 3) |
| Brak uderzeń przez 5 s przy palcu | `tetno = -1` (nie pokazujemy starej wartości) |
| Zegar procesora zawieszki | 80 MHz zamiast 240 MHz (`setCpuFrequencyMhz` w `zawieszka.ino`), szacunkowo ok. 15–20 mA mniej; SPI, I²C i `millis()` bez zmian. Działanie na płytce do sprawdzenia |

## Do zgłoszenia zespołowi

- TMP117: adres **0x49** (w ustaleniach było 0x48).
- **Decyzja: dwie magistrale I²C na ESP32-S3.** TMP117 na `Wire` (SDA 8, SCL 9), MAX30102 na `Wire1` (SDA 17, SCL 18).
  Uszkodzony kabel do palca nie wyłącza temperatury, a każdy kabel jest krótszy. Piny 17 i 18 nie były zajęte.
  Zmiana w `wspolne.h`: `PIN_I2C_TEMP_SDA/SCL` i `PIN_I2C_PULS_SDA/SCL` (używa ich tylko `czujniki.cpp`).
  3V3 i GND trzeba rozgałęzić do obu czujników.
- **Zawieszka na 80 MHz** (oszczędność prądu). Na starcie Serial pokazuje `[zawieszka] CPU: 80 MHz`.
- `zawieszka/ekran.cpp` (O4): `#include <GxEPD2_BW.h>` musi być **przed** `#include <Fonts/...>`, inaczej Arduino nie znajduje czcionek (`Fonts/FreeSans9pt7b.h: No such file or directory`).

## Pliki

| Plik | Co robi | Kiedy użyć |
| --- | --- | --- |
| `testy/Czujniki/test_skaner_i2c` | szuka urządzeń na obu magistralach I²C | coś nie odpowiada: kable, adres, zasilanie |
| `testy/Czujniki/test_oba` | TMP117 + MAX30102 naraz: temperatura, IR, tętno, SpO₂ | sprawdzenie czujników, strojenie MAX30102 |
| `testy/Czujniki/test_wynik` | 74 testy logiki wyniku i alarmów, bez czujników | po każdej zmianie progów lub alarmów |
| `zawieszka/czujniki.h/.cpp` | docelowy kod O1 (w budowie) | |

Piny w testach są dla ESP32-DevKit (WROOM-32). Na ESP32-S3 zmienić stałe `PIN_...` na górze szkicu.
Ustalanie temperatury sprawdzono osobnym szkicem; jego kod trafia do `czujniki.cpp`.
