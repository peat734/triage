# BHL12 - triage
Projekt drużyny Michałki.

## Struktura repo

```
platformio.ini        konfiguracja: płytka, biblioteki, środowiska (env) do wgrywania
src/
  zawieszka/          ZAWIESZKA na pacjencie (ESP32-S3), env: zawieszka
    main.cpp          setup() + loop() zawieszki
    Config.h          piny, progi, lista breloków lekarzy
    czujniki/         jedna klasa = jeden czujnik (MAX30102, TMP117, ADXL345)
    ...               wynik ryzyka, alarmy, LED/buzzer, NFC (CzytnikBrelokow), e-papier: osobne klasy
  bramka/             BRAMKA przy lekarzu (ESP32-S3), env: bramka
    main.cpp          setup() + loop() bramki
    ...               pamięć pacjentów, komendy do zawieszek, serwer HTTP, buzzer: osobne klasy
  wspolne/            kod dla OBU płytek: LoRa (UART E220), formaty wiadomości
  testy/              jeden plik = jeden test sprzętu, każdy ma swój env test_<nazwa>
data/                 pliki strony dla tabletu (HTML/CSS/JS), wgrywane do pamięci bramki (LittleFS)
docs/                 instrukcje dla zespołu
```

Jak wgrać kod na płytkę: [docs/wgrywanie.md](docs/wgrywanie.md)

## Zasady

- C++ (Arduino) w PlatformIO, programujemy obiektowo: jedna klasa = jedna odpowiedzialność, para plików `Nazwa.h` + `Nazwa.cpp`.
- Bez komentarzy w kodzie. Nazwy po polsku bez ogonków, numery rejestrów jako nazwane stałe.
- Piny, progi i stałe tylko w `Config.h`, nie rozrzucone po kodzie.
- Kod używany przez obie płytki trafia do `src/wspolne/`, nigdy nie kopiujemy go do `zawieszka/` ani `bramka/`.
- Biblioteki z zewnątrz dopisujemy w `platformio.ini` (`lib_deps`), nie kopiujemy ich do repo.
- Nowa część sprzętu: najpierw test w `src/testy/` i nowy env w `platformio.ini`, dopiero potem użycie w `main.cpp`.

## Gdzie co dodać

| Chcę... | Gdzie |
| --- | --- |
| dodać / zmienić czujnik | `src/zawieszka/czujniki/` |
| zmienić próg alarmu, pin | `src/zawieszka/Config.h` / `src/bramka/Config.h` |
| zmienić format wiadomości radiowej | `src/wspolne/` (zmiana działa po obu stronach) |
| zmienić wygląd strony na tablet | `data/` |
| przetestować kawałek sprzętu | `src/testy/<nazwa>.cpp` + `[env:test_<nazwa>]` w `platformio.ini` |
| dodać bibliotekę | `lib_deps` w `platformio.ini` (po uzgodnieniu z zespołem) |
