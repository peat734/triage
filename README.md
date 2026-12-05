# BHL12 - triage
Projekt drużyny Michałki.

## Struktura repo

```
wspolne/          kod wgrywany na OBA ESP32: obsługa LoRa (UART E220), format wiadomości
modul/            ESP32-S3 przy pacjencie
  main.py         start + główna pętla modułu
  config.py       piny, ID pacjenta, progi alarmów, interwały
  czujniki/       jeden plik = jeden czujnik (MAX30102, ADXL345, TMP117)
  ...             alarmy, diody/brzęczyk/przyciski - osobne pliki w modul/
bramka/           ESP32 przy lekarzu
  main.py         start + główna pętla bramki
  config.py       piny, ustawienia Wi-Fi
  ...             pamięć pacjentów, serwer HTTP, NFC - osobne pliki w bramka/
  www/            strona dla tabletu (HTML/CSS/JS)
testy/            testy logiki uruchamiane na laptopie (zwykły Python)
  sprzet/         krótkie skrypty sprawdzające jedną część na płytce (LoRa hello, skan I²C...)
docs/             instrukcje dla zespołu
wgraj.sh          wgrywa modul/ lub bramka/ razem z wspolne/ na płytkę
```

Jak wgrać kod na płytkę: [docs/wgrywanie.md](docs/wgrywanie.md)

## Zasady

- MicroPython na obu płytkach, programujemy obiektowo: jedna klasa = jedna odpowiedzialność.
- Piny, progi i stałe tylko w `config.py`, nie rozrzucone po kodzie.
- Logika (liczenie pulsu/oddechu, alarmy, format wiadomości) nie importuje `machine`, żeby dało się ją testować na laptopie.
- Kod używany przez obie płytki trafia do `wspolne/`, nigdy nie kopiujemy go do `modul/` ani `bramka/`.
- Nowa część sprzętu: najpierw skrypt w `testy/sprzet/`, dopiero potem klasa w `modul/` lub `bramka/`.

## Gdzie co dodać

| Chcę... | Gdzie |
| --- | --- |
| dodać / zmienić czujnik | `modul/czujniki/<czujnik>.py` |
| zmienić próg alarmu, pin | `modul/config.py` / `bramka/config.py` |
| zmienić format wiadomości radiowej | `wspolne/` (zmiana działa po obu stronach) |
| zmienić wygląd strony na tablet | `bramka/www/` |
| przetestować kawałek sprzętu | `testy/sprzet/` |
