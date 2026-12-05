# Triage – projekt na BEST Hacking League 2026 (kategoria Hardware)

Źródło wymagań: `Triage_opis_projektu.pdf` (zaakceptowany opis projektu, poza repo). Przy sprzeczności PDF wygrywa.

## O projekcie

Triage to elektroniczna **zawieszka** dla rannych w zdarzeniu masowym (katastrofa, blackout, klęska żywiołowa).
Sama pilnuje tętna, saturacji i temperatury, a przy pogorszeniu alarmuje lekarza na tablecie przez radio LoRa,
bez internetu i bez zasilania z sieci.

Zadanie hackathonu: „Autonomiczny Węzeł Przetrwania”, czyli działanie off-grid (ogniwa, LoRa, własne Wi-Fi bramki).

**Termin: 6.12.2026, 12:00.** Liczy się działające demo, nie idealny kod.

## Zasady medyczne (nie łamać w kodzie ani w UI)

- Kolor segregacji (metoda START) **nadaje lekarz na tablecie**. Zawieszka go tylko pokazuje (LED-y + napis na e-papierze).
- Urządzenie **tylko mierzy i ostrzega**, nie podejmuje decyzji i samo nie zmienia koloru.
- Kolory: zielony, żółty, czerwony, czarny. **Przy kolorze czarnym zawieszka przestaje alarmować.**
- Mówimy „wynik **oparty na** NEWS2”, bo nie mierzymy oddechu, ciśnienia ani świadomości.
- To prototyp, nie certyfikowany sprzęt medyczny. Progi są ustawione na potrzeby demo.

## Architektura

```
[Brelok NFC lekarza] → [RC522]
                          ↓
[MAX30102 palec] → [ZAWIESZKA ESP32-S3] ⇄ LoRa E220 868 MHz ⇄ [BRAMKA ESP32-S3] → Wi-Fi „TRIAGE” → [Tablet lekarza]
[TMP117 pacha]   →   e-papier, LED, buzzer                         buzzer
```

- **Zawieszka** (folder `src/zawieszka/`): mierzy, liczy wynik ryzyka, decyduje o alarmie, pokazuje kartę pacjenta na e-papierze,
  steruje LED-ami i buzzerem, czyta breloki NFC, wysyła pomiary i wykonuje komendy z bramki.
  Ma **„oryginał”** danych swojego pacjenta (pomiary, kolor, imię, kto sprawdzał).
- **Bramka** (folder `src/bramka/`): stoi centralnie. Odbiera pomiary, trzyma **kopię** ostatnich danych wszystkich pacjentów,
  wysyła komendy do zawieszek, tworzy Wi-Fi i serwuje stronę dla tabletu, ma buzzer alarmowy.
  Gdy bramka padnie, nic nie ginie: zawieszki po jej powrocie znowu wysyłają dane.
- **Tablet:** tylko przeglądarka podłączona do Wi-Fi bramki. Internet nie jest potrzebny.

## Sprzęt

| Część | Gdzie | Interfejs | Uwagi |
| --- | --- | --- | --- |
| ESP32-S3 DevKit (WROOM-1) | zawieszka **i** bramka | – | mózg urządzenia |
| E220-900T22D (LoRa 868 MHz) ×2 | zawieszka + bramka | UART | zasilany z linii 5 V |
| GY-MAX30102 | zawieszka, klips na palec na kablu | I²C, 0x57 | tętno i SpO₂ |
| TMP117 | zawieszka, pod pachą na kablu | I²C, 0x48 | temperatura ciała |
| RC522 (13,56 MHz) | **zawieszka** | SPI | czyta breloki lekarzy |
| Breloki NFC 13,56 MHz | lekarze, ratownicy | – | podpis „sprawdzony”, ID L1, L2… |
| E-papier 2,9" 296×128 | zawieszka | SPI | karta pacjenta, raczej czarno-biały |
| Listwa LED WS2812 + buzzer | zawieszka | 1 pin danych + GPIO | kolor, alarm, szukanie |
| Buzzer | bramka | GPIO | alarm przy lekarzu |
| 18650 3500 mAh, koszyk, TP4056, Step-Up 5 V | zawieszka | – | zasilanie i ładowanie |
| ADXL345 (GY-291) | zawieszka (do decyzji) | I²C, 0x53 | sterownik działa; ewentualnie wykrywanie ruchu |

Czujniki I²C wiszą na wspólnych SDA/SCL, adresy się nie powtarzają. RC522 i e-papier mogą dzielić SPI (SCK, MOSI, MISO), każdy z osobnym CS.

### Piny (DO UZUPEŁNIENIA po okablowaniu)

Propozycje. Zawsze sprawdź z faktycznym podłączeniem i popraw tutaj oraz w `Config.h`.

- Zawieszka: I²C SDA = GPIO8, SCL = GPIO9 (sprawdzone z ADXL345) · E220 UART1: RX = GPIO18, TX = GPIO17, M0 i M1 do GND ·
  SPI (RC522 + e-papier): SCK = GPIO12, MOSI = GPIO11, MISO = GPIO13 · RC522: SS = GPIO10, RST = GPIO14 ·
  e-papier: CS, DC, RST, BUSY = ? · WS2812 = ? · buzzer = ?
- Bramka: E220 UART1: RX = GPIO18, TX = GPIO17, M0 i M1 do GND · buzzer = ?

### Zasilanie zawieszki

- Ogniwo → koszyk → TP4056 → Step-Up **5 V** → pin 5V ESP32-S3. E220 też z linii 5 V.
- ⚠️ **Nigdy ogniwa bezpośrednio do pinu 3V3** (4,2 V może uszkodzić ESP32).
- ⚠️ **Przetwornicę ustawić potencjometrem na 5 V przed podłączeniem ESP32.**
- Jeśli TP4056 ma OUT+/OUT−, zasilanie bierzemy z nich (ochrona przed rozładowaniem).
- Średni pobór ok. 60–80 mA, cel 30–40 h pracy. Oszczędzanie: e-papier rzadko, LED-y tylko przy alarmie i szukaniu.

## LoRa E220 – najważniejsze

- Tryb normalny (przezroczysty): **M0 = LOW, M1 = LOW**. Co ESP32 wyśle do UART jednego modułu, wychodzi z UART drugiego.
- Tryb konfiguracji: M0 = HIGH, M1 = HIGH. Oba moduły muszą mieć ten sam kanał, adres i prędkość radia.
- Częstotliwość: 850,125 MHz + numer kanału, więc ok. 868 MHz to kanał 18. Domyślny UART: 9600 baud.
- W trybie przezroczystym wystarczy `HardwareSerial` (`Serial1.begin(9600, SERIAL_8N1, RX, TX)`), bez dodatkowej biblioteki.
- ⚠️ **Nigdy nie nadawać bez przykręconej anteny**, bo można spalić moduł.
- ⚠️ W paśmie 868 MHz wolno nadawać ok. **1% czasu**. Nie wysyłać w pętli bez przerwy.
- Wszystkie zawieszki słyszą wszystko, każda reaguje tylko na swoje ID.

## Komunikacja (jedna linia tekstu zakończona `\n`, pola rozdzielone `;`)

### Zawieszka → bramka: pomiary

```
id;tetno;spo2;temp;wynik;alarm;bateria;sprawdzil
P3;92;95;36.6;2;0;80;L1
```

- `alarm`: `0` brak, `1` pogorszenie, `3` popraw czujnik (zsunięty klips)
- `wynik`: suma punktów ryzyka, `sprawdzil`: ID ostatniego breloka (np. `L1`)
- Brak odczytu: `-`
- Zwykła wysyłka co **15–30 s + losowe przesunięcie 0–5 s** (żeby zawieszki nie nadawały naraz).
- Alarm i przyłożenie breloka wysyłane **od razu**.

### Bramka → zawieszka: komendy

```
P3;KOLOR;R
P3;DANE;Jan Kowalski;przy wejściu B
P3;ZNAJDZ
```

- Kolory: `G` zielony, `Y` żółty, `R` czerwony, `K` czarny.
- Zawieszka odsyła potwierdzenie, np. `P3;OK;KOLOR`.
- Bez potwierdzenia bramka powtarza komendę co kilka sekund. Tablet pokazuje zmianę **dopiero po potwierdzeniu**.

## Wynik ryzyka (oparty na NEWS2, progi demo)

| Parametr | 3 pkt | 2 pkt | 1 pkt | 0 pkt | 1 pkt | 2 pkt | 3 pkt |
| --- | --- | --- | --- | --- | --- | --- | --- |
| SpO₂ (%) | ≤91 | 92–93 | 94–95 | ≥96 | – | – | – |
| Tętno (/min) | ≤40 | – | 41–50 | 51–90 | 91–110 | 111–130 | ≥131 |
| Temperatura (°C) | ≤35,0 | – | 35,1–36,0 | 36,1–38,0 | 38,1–39,0 | ≥39,1 | – |

- **Alarm (1):** suma ≥ 5 **albo** 3 punkty z jednego parametru.
- **Trend:** spadek SpO₂ o 5 punktów w kilka minut też daje alarm 1.
- **Zsunięty klips** (MAX30102 nie widzi palca) → alarm 3 „popraw czujnik”: łagodniejszy sygnał, nie alarm medyczny.
- Temperatura pod pachą ustala się 5–10 min: do tego czasu „POMIAR…” i **bez alarmu z temperatury**.
- Puls przy ruchu bywa przekłamany: uśredniamy, a przy złym sygnale „popraw czujnik” zamiast alarmu.
- Przy kolorze czarnym brak alarmów.

## Zawieszka: zachowanie

- **Alarm:** piszczy i miga, wysyła alarm od razu.
- **Znajdź (komenda `ZNAJDZ`):** głośno piszczy i błyska LED-ami, aż ktoś przyłoży brelok.
- **Brelok NFC:** przyłożenie = „sprawdziłem tego pacjenta”. Zapisuje kto i kiedy, wyłącza szukanie,
  **wycisza alarm na 5 minut**. Jeśli po 5 min stan dalej jest zły, alarm wraca.
  Działają **tylko breloki z listy zapisanej w zawieszce** (UID → ID lekarza, np. L1). Przypadkowa karta niczego nie wyłączy.
  Na breloku nie zapisujemy danych, czytamy tylko jego UID.
- **E-papier:** numer zawieszki, imię i nazwisko (albo „NN”), kolor **słowami** na czarnym pasku, tętno, SpO₂, temperatura,
  wynik i stan słownie, kto i kiedy sprawdził, „stan na 12:52”, bateria.
  Stany specjalne: „POMIAR…”, „ALARM: SPRAWDŹ”, „SZUKANY PRZEZ LEKARZA”, „POPRAW CZUJNIK”; przy czarnym tylko numer, imię i „CZARNY”.
  Odświeżanie od razu przy zmianie koloru, danych, alarmie, szukaniu i breloku, poza tym co 2–5 min.

```
┌──────────────────────────────────────────────┐
│ P3  Jan Kowalski                    ▮▮▮▯ 80% │
│ ████████  ŻÓŁTY  ████████                    │
│ HR 92    SpO₂ 95%    36,6°C                  │
│ Wynik: 2 · stabilny                          │
│ Sprawdzony: L1 12:40 · Stan na 12:52         │
└──────────────────────────────────────────────┘
```

## Bramka i tablet

- Bramka tworzy Wi-Fi **„TRIAGE”** (Access Point). Tablet otwiera `http://192.168.4.1`.
- Lista pacjentów **od najwyższego wyniku ryzyka**, alarmy na czerwono z dźwiękiem.
- Przy pacjencie: pomiary, kolor, miejsce, „ostatnio sprawdzony: L1, 3 min temu”, „brak sygnału” po ponad 60 s ciszy.
- Akcje: ustaw kolor, wpisz dane pacjenta (imię i nazwisko albo „NN”, miejsce), znajdź pacjenta.
- Przycisk „Start monitoringu” na początku, bo przeglądarka nie odtworzy dźwięku bez kliknięcia.
- Strona sama się odświeża (np. `fetch` co 1–2 s). Bez powiadomień push (wymagają internetu).
- Bramka stoi centralnie i wyżej, z dala od metalu, antena LoRa pionowo. Przed demo test zasięgu Wi-Fi.

## Ryzyka techniczne

- GY-MAX30102 bywa z rezystorami podciągającymi do 1,8 V i ESP32 go nie widzi → skaner I²C; brak 0x57 = zewnętrzne rezystory do 3,3 V.
- Długie kable I²C (palec, pacha) → **I²C 100 kHz**, skręcone przewody, rezystory 2,2–4,7 kΩ, kable do ok. 60 cm.
- MAX30102 na długim kablu to największe ryzyko, testujemy go jako pierwszy.

## Do decyzji zespołu

- Ile zawieszek pokazujemy (2× E220 = 1 zawieszka + bramka; reszta dokupiona albo symulowana w bramce z oznaczeniem).
- Akcelerometr: wykrywanie ruchu (mniej fałszywych alarmów) czy rezygnujemy.
- Bramka: sam buzzer czy też OLED na wypadek awarii tabletu.
- Obudowa (druk 3D): wymiary, kto projektuje.
- Lista breloków: ile i jakie ID (L1, L2…).

## Kolejność pracy

1. LoRa: zawieszka wysyła „hello”, bramka wypisuje je w Serial Monitorze.
2. MAX30102 na kablu: tętno i SpO₂.
3. TMP117 na kablu: temperatura.
4. Logika zawieszki: wynik ryzyka, alarmy, LED, buzzer, wysyłka z losowym przesunięciem.
5. Bramka: odbiór, pamięć pacjentów, potwierdzenia.
6. Strona na tablet: lista, kolory, dane pacjenta, „znajdź”.
7. Komendy bramka → zawieszka: kolor, dane, znajdź.
8. Czytnik NFC i breloki.
9. E-papier: karta pacjenta.
10. Zasilanie z ogniwa przez przetwornicę 5 V.
11. Obudowa, montaż, testy scenariusza demo, nagranie wideo jako plan B.

## Do oddania (do 6.12, 12:00)

- Prezentacja (link) i dokumentacja techniczna mailem, tytuł `[BHL][HW][Nazwa drużyny]`.
- Pitch: 8 min prezentacji + 5 min pytań. Punktacja: pomysłowość 30%, związek z tematem 20%, praktyczność 20%, design 20%, kompletność 10%.

## Jak pracować z kodem (wskazówki dla Claude)

- Zespół to studenci IoT: znają podstawy Arduino/ESP i Pythona, dopiero się uczą. Tłumacz prosto i krok po kroku.
- Język: **C++ (Arduino) w PlatformIO** na obu ESP32-S3, programujemy **obiektowo** (jedna klasa = jedna odpowiedzialność, `Nazwa.h` + `Nazwa.cpp`).
- **Bez komentarzy w kodzie.** Kod ma się tłumaczyć sam: nazwy klas, metod, zmiennych i komunikaty po polsku bez ogonków, numery rejestrów jako nazwane stałe (`static constexpr`). Wyjaśnienia dawaj w czacie.
- Kod czytelny i wydajny. Struktura folderów i zasady: `README.md`. Wgrywanie na płytkę: `docs/wgrywanie.md`.
- `src/zawieszka/` = zawieszka, `src/bramka/` = bramka, `src/wspolne/` = kod na obie (LoRa, formaty wiadomości), `src/testy/` = testy sprzętu.
- Każdy program to osobny env w `platformio.ini`. Nowy test sprzętu = plik `src/testy/<nazwa>.cpp` + `[env:test_<nazwa>]` oparty na sekcji `[zawieszka_kod]`.
- Po każdej zmianie kod musi się kompilować: `pio run -e <env>` dla każdego env, którego dotyczy zmiana.
- Logikę (wynik ryzyka, alarmy, formaty wiadomości) trzymaj w klasach bez zależności od pinów i sprzętu, żeby była prosta do sprawdzenia.
- Pętla `loop()` nie może się blokować: zamiast `delay()` w kodzie głównym używaj `millis()`.
- Małe kroki, które da się od razu przetestować na sprzęcie. Każdą nową część najpierw w osobnym teście w `src/testy/`.
- Przy każdej zmianie podaj, co podłączyć do których pinów i jak sprawdzić, że działa (co ma się pojawić w Serial Monitorze).
- Nie dodawaj nowych części ani bibliotek spoza listy bez pytania. Biblioteki tylko przez `lib_deps` w `platformio.ini`.
- Biblioteki: RC522 → `miguelbalboa/MFRC522`. Planowane (do dodania przy danej części): MAX30102 → SparkFun MAX3010x, e-papier → GxEPD2.
- Wolimy prosty, czytelny kod niż sprytny. Bez skomplikowanej architektury.
- Gdy coś nie działa, najpierw podejrzewaj okablowanie, zasilanie, adresy I²C i prędkość UART.

## Status

- [ ] LoRa: komunikacja zawieszka ⇄ bramka
- [ ] MAX30102: tętno i SpO₂
- [ ] TMP117: temperatura
- [ ] Logika zawieszki: wynik ryzyka, alarmy, LED, buzzer
- [ ] Bramka: odbiór, pamięć pacjentów, potwierdzenia
- [ ] Strona na tablet
- [ ] Komendy bramka → zawieszka
- [ ] NFC: RC522 w zawieszce, breloki
- [ ] E-papier
- [ ] Zasilanie z ogniwa
- [ ] Obudowa, demo, wideo
- [x] ADXL345: działał na sprzęcie w MicroPythonie; wersja C++ (`test_adxl345`) do sprawdzenia na płytce, dalsze użycie do decyzji
