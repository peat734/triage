# O3: bramka – Wi-Fi, strona dla tabletu, OLED, buzzer, LoRa bramki – dziennik pracy

Zakres O3: Wi-Fi „TRIAGE”, serwer i strona dla tabletu, OLED z przyciskami, buzzer bramki.
Dodatkowo: LoRa bramki (`bramka/lora.h/.cpp`) dostosowana do zawieszki z `testy/test_zawieszka_lora_v2`.
Plik do bieżącego sprawozdania i do dokumentacji technicznej.

## Dla zespołu: jak podłączyć bramkę

### Podłączenie (ESP32-S3 DevKitC-1)

| Część | Pin modułu | Pin ESP32-S3 |
| --- | --- | --- |
| **Ra-02 LoRa (tylko 3V3!)** | 3.3V | 3V3 |
| | GND | GND |
| | NSS | GPIO5 |
| | RST | GPIO6 |
| | DIO0 | GPIO7 |
| | SCK | GPIO12 |
| | MOSI | GPIO11 |
| | MISO | GPIO13 |
| **OLED 1,3" SH1106 (I²C, 0x3C)** | VCC / GND | 3V3 / GND |
| | SDA / SCL | GPIO17 / GPIO18 |
| **Przycisk ▲ (góra)** | jedna nóżka / druga | GPIO16 / GND |
| **Przycisk ▼ (dół)** | jedna nóżka / druga | GPIO15 / GND |
| **Przycisk START** | jedna nóżka / druga | GPIO14 / GND |
| **Buzzer aktywny** | + (sygnał) / − | GPIO4 / GND |

- Przyciski mają wewnętrzny pull-up: puszczony = 1, wciśnięty = 0. Przycisk czteronóżkowy podłączamy **po przekątnej**, bo nóżki po jednej stronie są ze sobą stale zwarte.
- Piny przycisków różnią się od wstępnej propozycji w ustaleniach (15/16/21): w kodzie są 16/15/14.
- Buzzer bramki włącza się stanem **HIGH**. Jeśli piszczy na odwrót, zmienić `STAN_WLACZONY` w `buzzer.cpp` na `LOW`.
- Ra-02: zasilanie **prosto z pinów 3V3 i GND płytki**, bez szyn płytki stykowej (patrz „Awaria Ra-02” niżej). Antena zawsze podłączona przed nadawaniem.

### Pliki i główna pętla

| Plik | Co robi |
| --- | --- |
| `bramka.ino` | `setup()`: `loraStart()`, `stronaSetup()`, `oledSetup()`, `buzzerSetup()`; `loop()`: odpowiednie `...Obsluga()` |
| `lora.h/.cpp` | odbiór pomiarów, potwierdzenia `ACK`, wysyłanie komend z tabletu z powtórzeniami |
| `strona.h/.cpp` | Wi-Fi, serwer, strona HTML, kopia danych pacjentów, kolejka komend |
| `oled.h/.cpp` | ekran startowy, ekran pacjenta, przyciski |
| `buzzer.h/.cpp` | dźwięk alarmu i „popraw czujnik” |

Wszystko działa na `millis()`, bez `delay()`. Każdy moduł działa dalej, gdy inny nie ruszy (np. brak OLED-a albo Ra-02 jest tylko wypisywany w Serial Monitorze).

## Wi-Fi i strona dla tabletu

- Sieć **TRIAGE**, hasło **triage2026** (`NAZWA_WIFI`, `HASLO_WIFI` w `strona.cpp`).
- Tablet otwiera **http://192.168.4.1** w zwykłej przeglądarce (Chrome), nie w okienku „Zaloguj się do sieci”, które Android otwiera sam.
- Internet nie jest potrzebny, strona jest w całości w pamięci bramki.

### Co jest na stronie

- Przycisk **„Start monitoringu”**: przeglądarka nie odtworzy dźwięku bez kliknięcia.
- Lista pacjentów odświeżana co **1,5 s**, od najpilniejszych: alarm na górze, potem według wyniku ryzyka, czarny na dole.
- Karta pacjenta: numer, imię i miejsce, kolor, tętno, SpO₂, temperatura, wynik, stan słownie, „sprawdzony: L1, 3 min temu”, bateria, czas od ostatniego sygnału i RSSI.
- Stany: **ALARM: SPRAWDŹ** (miga na czerwono), **POPRAW CZUJNIK**, **BRAK SYGNAŁU** po ponad 60 s ciszy, **SZUKANY**.
- Dźwięk na tablecie: alarm co 1,5 s, „popraw czujnik” cichy pisk co 6 s.
- Akcje: **Zielony / Żółty / Czerwony / Czarny** (czarny wymaga potwierdzenia), **Znajdź**, **Dane**.
- **Dane** otwiera formularz na stronie: imię i nazwisko (puste = „NN”) oraz miejsce, do 30 znaków.
- Dopisek „(wysyłanie…)” przy kolorze i danych znika, gdy zawieszka odpowie `OK`.

### Adresy serwera

| Adres | Metoda | Pola | Co robi |
| --- | --- | --- | --- |
| `/` | GET | – | strona |
| `/dane` | GET | – | JSON z listą pacjentów |
| `/kolor` | POST | `id`, `k` (`G`/`Y`/`R`/`K`) | komenda `TRI;id;KOLOR;k` |
| `/pacjent` | POST | `id`, `imie`, `miejsce` | komenda `TRI;id;DANE;imie;miejsce` |
| `/znajdz` | POST | `id` | komenda `TRI;id;ZNAJDZ` |

Średnik w tekście od lekarza zamieniamy na przecinek, żeby nie psuł formatu wiadomości.
Pamięć: do **30 pacjentów**, do **8 komend** czekających w kolejce strony (gdy pełna, tablet pokazuje „kolejka pełna, spróbuj za chwilę”).

## OLED i przyciski

**Ekran startowy:**
```
TRIAGE  tablety: 1
Pacjenci 5            (duża czcionka)
ALARM 2: P3 P5        (migający, odwrócony pasek)
Czujnik 1: P2
Brak sygn 1: P4
```
Gdy numerów jest więcej niż się zmieści: „ALARM 7: P1 P2 P3 +4”.

**Ekran pacjenta:** numer i pozycja („P3 2/5”, miga „ALARM!”, gdy ktokolwiek ma alarm), imię i miejsce (bez polskich liter, bo czcionka ich nie ma), kolor na czarnym pasku, tętno, SpO₂, temperatura, wynik, kto i kiedy sprawdził, czas od sygnału. Przy czarnym tylko numer, imię i kolor.

**Przyciski:** ▼ następny pacjent, ▲ poprzedni (w kółko: start → P1 → … → Pn → start), START wraca do ekranu startowego.
Po 30 s bez kliknięcia OLED sam wraca do ekranu startowego. Ekran pamięta pacjenta po numerze, więc nie skacze, gdy zmieni się kolejność.

## Buzzer bramki

| Stan | Dźwięk |
| --- | --- |
| Start bramki | krótki pisk 150 ms (buzzer działa) |
| Któryś pacjent ma alarm (nie czarny, ma sygnał) | podwójny pisk co 1,6 s |
| Tylko „popraw czujnik” | krótki pisk 60 ms co 5 s |
| Brak alarmów | cisza |

## LoRa bramki (zgodna z `test_zawieszka_lora_v2`)

Ustawienia jak w całym projekcie: 434 MHz, SF9, 125 kHz, CR 4/5, sync `0x3A`, 10 dBm, CRC.

| Kierunek | Wiadomość | Co robi bramka |
| --- | --- | --- |
| zawieszka → bramka | `TRI;P1;nr;tetno;spo2;temp;wynik;alarm;bateria;sprawdzil` | zapisuje pomiar, odsyła `TRI;P1;ACK;nr` |
| bramka → zawieszka | `TRI;P1;KOLOR;R`, `TRI;P1;DANE;imie;miejsce`, `TRI;P1;ZNAJDZ` | komendy z tabletu |
| zawieszka → bramka | `TRI;P1;OK;KOLOR` / `DANE` / `ZNAJDZ` | kasuje komendę z kolejki, na tablecie znika „(wysyłanie…)” |

- Wiadomości bez `TRI;` (inne drużyny) są ignorowane.
- Komendy powtarzane co **3 s + losowo 0–1 s**, maks. **10 razy**, aż zawieszka odpowie `OK`. Potem Serial: `[lora] P1 KOLOR nie dotarlo - zawieszka nie odpowiada`.
- `ACK` wysyłany z losowym opóźnieniem 50–300 ms, żeby dwie zawieszki i bramka nie nadawały naraz.
- Nadawanie nie blokuje pętli (`endPacket(true)`), maks. jedna wysyłka na obrót `loop()`, kolejka do 12 wysyłek. Nowa komenda tego samego typu dla tej samej zawieszki zastępuje starą (np. dwa kliknięcia koloru).
- Uwaga: w zawieszce v2 `ID_ZAWIESZKI` to na sztywno „P1”. Druga zawieszka musi mieć „P2”.

## Testy

| Co | Jak | Co ma się pojawić |
| --- | --- | --- |
| Strona, OLED, buzzer bez radia | wklejać linie z `testy/komendy_bramka.txt` w Serial Monitor (115200, koniec linii LF) | pacjenci na tablecie i OLED-zie, alarmy, piski |
| Sam moduł Ra-02 | `testy/test_lora_bramka` | `[1/3] Wersja ukladu: 0x12 OK`, `[2/3] Radio OK`, co 5 s `[TX] TRI;TEST;n wyslane` |
| Radio bramka ⇄ zawieszka | bramka + zawieszka v2 obok siebie | `[lora RX -xx dBm] TRI;P1;...`, `[lora TX] TRI;P1;ACK;nr` |
| Start bramki | Serial Monitor + RESET | `[lora] Ra-02 OK, nasluchuje na 434 MHz`, `[strona] Wi-Fi TRIAGE gotowe…`, `[oled] ekran gotowy`, `[buzzer] gotowy na GPIO4` |

`[oled] przyciski ... GORA GPIO16=1 DOL GPIO15=1 START GPIO14=1` przy starcie pokazuje stan przycisków: 0 przy puszczonym przycisku = zwarcie do GND albo zły pin.

## Dziennik: problemy i rozwiązania

1. **Przyciski nie działały (▲ i START).** Przyczyna: przyciski czterostykowe podłączone nóżkami z jednej strony, które są zwarte na stałe. Rozwiązanie: podłączenie po przekątnej. Dodane komunikaty o stanie przycisków w Serial Monitorze.
2. **Dostosowanie LoRa bramki do zawieszki v2.** Stara wersja bramki miała inny format (bez `TRI;`), częstotliwość 433 MHz, sync `0x12` i inne piny. Zgodnie z ustaleniem „dostosowujemy bramkę do zawieszki, nie odwrotnie” `bramka/lora.cpp` napisany od nowa pod format i ustawienia `test_zawieszka_lora_v2`, bez zmian w kodzie zawieszki.
3. **Znaczniki konfliktu po merge'u** w `bramka/lora.h/.cpp` na `main`. Przywrócona poprawna wersja z gałęzi `bramka`.
4. **Kompilacja w PlatformIO na Windowsie:** `#include <LoRa.h>` trafiał w `bramka/lora.h`, bo Windows nie rozróżnia wielkości liter. Naprawione tylko lokalnie flagą w `platformio.ini` (plik nie trafia do repo). Arduino IDE tego problemu nie ma.
5. **Awaria Ra-02 w bramce.** Test pokazywał `Wersja ukladu: 0xFF` (moduł nie odpowiada). Diagnostyka krok po kroku:
   - skaner pinów SPI wykluczył pomylone przewody: MISO stale bez odpowiedzi,
   - NSS miało 1 V zamiast 3,3 V, a samo GPIO5 bez przewodu dawało 3,3 V, czyli coś ściągało linię do masy,
   - znalezione zwarcie NSS–GND, potem zwarcie 3V3–GND (płytka znikała z USB, ESP32 się nie uruchamiał) w przewodach i na płytce stykowej,
   - po usunięciu zwarć moduł dalej ściągał RST i NSS w dół (RST spadało z 3,2 V do 1,6 V), więc był uszkodzony w środku,
   - po wymianie na inny Ra-02: `0x12 OK`, radio nadaje.

   Wnioski: Ra-02 zasilać przewodami prosto do pinów 3V3/GND, przed włączeniem sprawdzić multimetrem, że 3V3–GND nie piszczy. **Uszkodzony moduł oznaczyć i odłożyć.**
6. **Nie dało się wpisać danych pacjenta na tablecie.** Przycisk „Dane” używał okienka `prompt()`, które tablety blokują (zwłaszcza okienko logowania do sieci na Androidzie). Zamienione na formularz na stronie, którego nie kasuje odświeżanie listy.

## Znane ograniczenia i do zrobienia

- Potwierdzenie czarnego koloru (`confirm()`) i komunikaty o błędach (`alert()`) dalej korzystają z okienek przeglądarki. W przeglądarce, która je blokuje, czarnego nie da się ustawić. Można zamienić na okienka na stronie jak formularz danych.
- Limit 30 znaków liczy bajty, a polska litera to 2 bajty, więc długie imię z ogonkami może zostać ucięte w połowie litery.
- Bramka trzyma tylko kopię danych: po restarcie lista na tablecie jest pusta, dopóki zawieszki nie wyślą kolejnych pomiarów (co 15–30 s).
