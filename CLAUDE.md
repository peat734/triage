# Triage – projekt na BEST Hacking League 2026 (kategoria Hardware)

## O projekcie

Triage to moduł zakładany rannemu po segregacji przy zdarzeniu masowym (katastrofa, blackout, klęska żywiołowa).
Moduł mierzy puls, saturację, oddech i temperaturę. Przy pogorszeniu alarmuje lekarza na tablecie
przez radio LoRa, bez internetu i bez zasięgu GSM.

Hackathon trwa 24 h. Liczy się działające demo, nie idealny kod.

## Zasady medyczne (nie łamać w kodzie ani w UI)

- Kolor segregacji (metoda START) **zawsze nadaje człowiek** (ratownik), nie urządzenie.
- Moduł tylko **monitoruje i alarmuje**: „możliwe pogorszenie, sprawdź”. Nie zmienia oficjalnego koloru sam.
- Przy alarmie moduł miga na czerwono i piszczy, a ratownik potwierdza nowy kolor albo kasuje alarm.
- Kolory: zielony (chodzi), żółty (stabilny, nie chodzi), czerwony (natychmiast), czarny (nie oddycha po udrożnieniu dróg oddechowych).
- To prototyp, nie certyfikowany sprzęt medyczny. Progi alarmów są ustawione na potrzeby demo.

## Architektura

```
[Czujniki] → [ESP32 modułu] → [LoRa E220] ~~~ radio 868 MHz ~~~ [LoRa E220] → [ESP32 bramki] → Wi-Fi „TRIAGE” → [Tablet lekarza]
                                                                                    ↑
                                                                            [Czytnik NFC RC522]
```

- **Moduł pacjenta:** mierzy, liczy wyniki, decyduje o alarmie, steruje diodami i brzęczykiem, wysyła wiadomość przez LoRa.
- **Bramka (przy lekarzu):** drugi ESP32 z drugim E220. Odbiera wiadomości, pamięta stan i historię pacjentów,
  czyta karty NFC, tworzy własną sieć Wi-Fi i serwuje stronę dla tabletu.
- **Tablet:** tylko przeglądarka. Łączy się z Wi-Fi bramki i otwiera jej stronę. Internet nie jest potrzebny.

## Sprzęt

| Część | Gdzie | Interfejs | Uwagi |
| --- | --- | --- | --- |
| ESP32-S3 DevKit | moduł | – | mózg modułu |
| ESP32 (drugi, z puli organizatorów) | bramka | – | mózg bramki, Wi-Fi AP |
| E220-900T22D (LoRa 868 MHz) ×2 | moduł + bramka | UART | „bezprzewodowy kabel” |
| GY-MAX30102 | moduł (klips na palec) | I²C, adres 0x57 | puls i SpO₂ |
| ADXL345 (GY-291) | moduł (na klatce piersiowej) | I²C, adres 0x53 | oddech z ruchu klatki |
| LSM6DS3 | zapas | I²C, adres 0x6A/0x6B | używamy tylko jednego akcelerometru |
| TMP117 | moduł | I²C, adres 0x48 | temperatura skóry, trend wychłodzenia |
| RC522 (13,56 MHz) | bramka | SPI | czyta karty NFC pacjentów |
| Pasek LED WS2812 | moduł | 1 pin danych | kolor segregacji, miganie przy alarmie |
| Brzęczyk, przyciski | moduł | GPIO | alarm dźwiękowy, ustawianie koloru |

Wszystkie czujniki I²C wiszą na tych samych dwóch pinach (SDA, SCL). Adresy się nie powtarzają.

### Piny (DO UZUPEŁNIENIA po okablowaniu)

Poniżej są propozycje. Zawsze sprawdź z faktycznym podłączeniem i popraw tutaj.

- Moduł (ESP32-S3): I²C SDA = GPIO8, SCL = GPIO9 (sprawdzone z ADXL345) · E220 na UART1: RX = GPIO18, TX = GPIO17, M0 i M1 do GND, AUX = ? · WS2812 = ? · brzęczyk = ? · przyciski = ?
- Bramka (ESP32): E220 na UART2: RX = GPIO16, TX = GPIO17, M0 i M1 do GND · RC522 (SPI): SS = GPIO5, RST = GPIO22, SCK = 18, MISO = 19, MOSI = 23

## LoRa E220 – najważniejsze

- Tryb normalny (przezroczysty): **M0 = LOW, M1 = LOW**. Co ESP32 wyśle do UART jednego modułu, wychodzi z UART drugiego.
- Tryb konfiguracji: M0 = HIGH, M1 = HIGH. Oba moduły muszą mieć ten sam kanał, adres i prędkość radia.
- Częstotliwość: 850,125 MHz + numer kanału, więc ok. 868 MHz to kanał 18.
- Domyślny UART modułu: 9600 baud.
- W trybie przezroczystym wystarczy zwykły `machine.UART` z MicroPythona, bez dodatkowej biblioteki.
- ⚠️ **Nigdy nie nadawać bez przykręconej anteny**, bo można spalić moduł.
- ⚠️ Limit czasu nadawania w paśmie 868 MHz: zwykła wysyłka **co 10–15 s**, alarm od razu. Nie wysyłać w pętli bez przerwy.

## Format wiadomości modułu → bramki

Jedna linia tekstu zakończona `\n`, pola rozdzielone średnikiem:

```
id;kolor;tetno;spo2;oddechy;temp;alarm;bateria
P1;Y;92;95;18;36.1;0;80
```

- `kolor`: `G` zielony, `Y` żółty, `R` czerwony, `K` czarny
- `alarm`: `0` brak, `1` możliwe pogorszenie, `2` możliwy brak oddechu, `3` popraw klips (zsunięty czujnik)
- Brak odczytu wartości: wpisać `-`
- Wiadomość ma być krótka (kilkadziesiąt bajtów).

## Alarmy (progi demo)

- brak ruchu klatki piersiowej przez 15 s → alarm 2
- oddechy > 30 lub < 10 na minutę → alarm 1
- SpO₂ < 90% albo spadek o 5 punktów w krótkim czasie → alarm 1
- tętno > 120 lub < 50 → alarm 1
- MAX30102 nie wykrywa palca → alarm 3 (łagodniejszy sygnał, nie czerwony)

## Bramka i tablet

- ESP32 bramki tworzy sieć Wi-Fi **„TRIAGE”** (tryb Access Point). Tablet otwiera `http://192.168.4.1`.
- Strona główna: lista pacjentów od najpilniejszego (najpierw alarmy, potem kolor). Przy alarmie kafelek na czerwono i dźwięk.
- Strona sama się aktualizuje (np. `fetch` co 1–2 s z `/api/patients` albo WebSocket).
- Przeglądarka blokuje dźwięk do pierwszego kliknięcia, więc na stronie ma być przycisk „Start monitoringu”.
- Pacjent bez wiadomości dłużej niż ~60 s → oznaczenie „brak sygnału”.
- Proponowane adresy: `/` lista, `/p/<id>` strona pacjenta (parametry, historia, alarmy, notatki), `/api/patients` dane w JSON, `/api/note` zapis notatki.
- Nie robimy prawdziwych powiadomień push, bo wymagają internetu.

## NFC

- Każdy moduł ma na stałe swoją kartę albo brelok NFC z tym samym numerem (moduł P1 ↔ karta P1).
- Lekarz przykłada kartę do RC522 przy bramce, a tablet przełącza się na stronę tego pacjenta.
- W bramce trzymamy tabelkę: UID karty → ID pacjenta.
- Na karcie **nie zapisujemy danych medycznych**, tylko identyfikator. Wszystkie dane są w bramce.
- Opcjonalnie: karty NTAG213/215 z zapisanym linkiem `http://192.168.4.1/p/<id>`, żeby telefon mógł otworzyć stronę sam (karty MIFARE Classic nie działają z iPhone'em; iPad nie ma NFC).

## Kolejność pracy

1. LoRa: jeden ESP32 co 2 s wysyła „hello”, drugi wypisuje to w terminalu (`mpremote`).
2. Czujniki po kolei, każdy osobno: MAX30102 → akcelerometr (oddech) → TMP117.
3. Logika modułu: wyniki, alarmy, LED, brzęczyk, wysyłka w formacie wyżej.
4. Bramka: odbiór i parsowanie wiadomości, pamięć pacjentów.
5. Wi-Fi AP i strona na tablet.
6. NFC przy bramce.
7. Obudowa, testy scenariusza demo, nagranie wideo jako plan B.

## Jak pracować z kodem (wskazówki dla Claude)

- Zespół to studenci IoT: znają podstawy Arduino/ESP i Pythona, dopiero się uczą. Tłumacz prosto i krok po kroku.
- Język: **MicroPython** na obu ESP32, programujemy **obiektowo** (jedna klasa = jedna odpowiedzialność).
- **Bez komentarzy w kodzie.** Kod ma się tłumaczyć sam: nazwy klas, metod, zmiennych i komunikaty po polsku bez ogonków, numery rejestrów jako nazwane stałe. Wyjaśnienia dawaj w czacie.
- Kod czytelny i wydajny. Struktura folderów i zasady: `README.md`. Wgrywanie na płytkę: `docs/wgrywanie.md` (`python wgraj.py modul|bramka PORT`).
- Logika (liczenie pulsu/oddechu, alarmy, format wiadomości) bez `import machine`, żeby dało się ją testować na laptopie.
- Zespół pracuje na Windowsie, Linuxie i macOS, więc skrypty pomocnicze piszemy w Pythonie, nie w bashu.
- Małe kroki, które da się od razu przetestować na sprzęcie. Każdą nową część najpierw w osobnym skrypcie w `testy/sprzet/`.
- Przy każdej zmianie podaj, co podłączyć do których pinów i jak sprawdzić, że działa (co ma się pojawić w terminalu po `mpremote connect PORT run ...`).
- Nie dodawaj nowych części ani bibliotek spoza listy bez pytania.
- Wolimy prosty, czytelny kod niż sprytny. Bez skomplikowanej architektury.
- Gdy coś nie działa, najpierw podejrzewaj okablowanie, zasilanie, adresy I²C i prędkość UART.

## Status

- [ ] LoRa: komunikacja moduł ↔ bramka
- [ ] MAX30102: puls i SpO₂
- [ ] Akcelerometr: oddech (sterownik ADXL345 działa na sprzęcie, liczenie oddechu do zrobienia)
- [ ] TMP117: temperatura
- [ ] Logika alarmów, LED, brzęczyk
- [ ] Bramka: odbiór i pamięć pacjentów
- [ ] Strona na tablet
- [ ] NFC
- [ ] Demo i prezentacja
