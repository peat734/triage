# Wgrywanie kodu na ESP32: tutorial od zera

Instrukcja dla macOS. Różnice dla Windowsa i Linuxa są na końcu.

Kroki **1–3** robisz raz na komputer, kroki **4–6** raz na płytkę, a kroki **7–9** przy każdej zmianie kodu.

---

## 1. Co trzeba mieć

- VS Code z rozszerzeniem **Python** (Microsoft)
- Python 3 (sprawdź w terminalu: `python3 --version`)
- **Kabel USB, który przesyła dane.** Wiele kabli tylko ładuje. Jeśli płytka się nie pojawia, najpierw wymień kabel.

## 2. Repo i terminal

```bash
git clone <adres repo>
```
W VS Code: **File → Open Folder → `triage`**, potem **Terminal → New Terminal**. Wszystkie polecenia poniżej wpisujesz w tym terminalu, w folderze `triage`. Polecenie `pwd` ma kończyć się na `/triage`.

## 3. Narzędzia (raz na komputer)

```bash
python3 -m venv .venv
source .venv/bin/activate
pip install esptool mpremote micropython-esp32-stubs
```
- `esptool` wgrywa MicroPythona na płytkę.
- `mpremote` wgrywa i uruchamia nasze pliki `.py`.
- `micropython-esp32-stubs` daje podpowiadanie kodu w VS Code.

W VS Code: `Cmd+Shift+P` → **Python: Select Interpreter** → wybierz `.venv`.

> **Po każdym otwarciu nowego terminala** uruchom `source .venv/bin/activate`. Na początku linijki ma być `(.venv)`.

---

## 4. Pobierz MicroPythona

To jeden plik **`.bin`**, niczego nie rozpakowujesz.

| Płytka | Plik | Adres wgrywania |
| --- | --- | --- |
| moduł: ESP32-S3 | https://micropython.org/resources/firmware/ESP32_GENERIC_S3-20260824-v1.29.0.bin | `0` |
| bramka: zwykły ESP32 | https://micropython.org/resources/firmware/ESP32_GENERIC-20260824-v1.29.0.bin | `0x1000` |

## 5. Znajdź port płytki

```bash
ls /dev/cu.*
```
Wykonaj to polecenie **przed** podłączeniem płytki i **po** podłączeniu. Port płytki to nowa pozycja na liście, zwykle `/dev/cu.usbmodem...` albo `/dev/cu.usbserial-...`.
`Bluetooth-Incoming-Port` i `debug-console` to porty Maca, a nie płytki.

ESP32-S3 ma **dwa gniazda USB-C** (UART i USB) i każde daje inny port. Jeśli podłączysz oba, zobaczysz dwa porty. Port z długim numerem (np. `usbmodem5B910690971`) to gniazdo UART i tego używamy.

Zapisz port w zmiennej, z której korzystają wszystkie polecenia dalej:
```bash
PORT=/dev/cu.usbmodem5B910690971
```
> Zmienna znika po zamknięciu terminala. Sprawdzisz ją przez `echo $PORT`.

## 6. Wgraj MicroPythona (raz na płytkę)

```bash
python -m esptool --chip esp32s3 --port $PORT erase-flash
python -m esptool --chip esp32s3 --port $PORT --baud 460800 write-flash 0 
```
Drugie polecenie wpisz do końca linijki ze spacją, potem **przeciągnij plik `.bin` z Findera do terminala** i naciśnij Enter.

Dla bramki (zwykły ESP32) zamień `esp32s3` na `esp32`, a adres `0` na `0x1000`.

Na końcu ma się pojawić `Hash of data verified`. Potem naciśnij **RST** na płytce i sprawdź:
```bash
mpremote connect $PORT
```
Po naciśnięciu Enter ma się pojawić `>>>`. Wpisz `print("hej")`, a płytka odpowie. Wychodzisz skrótem **`Ctrl+]`**.

---

## 7. Wgraj nasz kod

```bash
python wgraj.py modul $PORT
```
albo `python wgraj.py bramka $PORT`. Skrypt kopiuje na płytkę cały folder `modul/` (lub `bramka/`) oraz `wspolne/`, a na końcu wypisuje, co jest na płytce. Działa na macOS, Linuxie i Windowsie.

Jeśli skrypt wypisze `Uzycie: ...`, to zmienna `PORT` jest pusta (sprawdź `echo $PORT`, krok 5) albo w nazwie folderu jest literówka.

## 8. Uruchom skrypt testowy

```bash
mpremote connect $PORT run testy/sprzet/adxl345_test.py
```
Skrypt uruchamia się prosto z laptopa i nie zapisuje się na płytce, a wyniki pojawiają się w terminalu. Zatrzymujesz go przez **`Ctrl+C`**.
Moduły, które skrypt importuje (`config`, `czujniki`...), muszą już być na płytce, więc najpierw krok 7.

## 9. Uruchom program główny

Po wgraniu (krok 7) płytka sama uruchamia `main.py` przy każdym starcie, także z powerbanku bez laptopa.
Żeby zobaczyć, co wypisuje:
```bash
mpremote connect $PORT
```
Potem naciśnij **RST** na płytce, a w terminalu pojawią się komunikaty z `main.py`.

---

## Gdy coś nie działa

| Objaw | Co zrobić |
| --- | --- |
| po podłączeniu płytki nie ma nowego portu | inny kabel (z przesyłem danych), drugie gniazdo na płytce, podłączenie bez huba |
| `Failed to connect` przy `esptool` | przytrzymaj **BOOT**, naciśnij i puść **RST**, puść **BOOT**, powtórz polecenie |
| esptool przerywa w połowie | usuń `--baud 460800` |
| `Must be pairs of an address and the binary filename` | zła ścieżka do `.bin`; przeciągnij plik do terminala |
| `could not open port` / `port is busy` | zamknij inny terminal, w którym działa `mpremote` |
| `ImportError: no module named 'config'` | kod nie jest wgrany, wykonaj krok 7 |
| `Adresy I2C: []` | okablowanie: 3V3, GND, zamienione SDA i SCL |
| `mpremote: cp: missing destination path` | podaj pełną ścieżkę na płytce, np. `cp plik.py :plik.py` (`wgraj.py` robi to sam) |

## Windows

Kroki są te same, różnią się tylko polecenia:

| Krok | macOS / Linux | Windows |
| --- | --- | --- |
| tworzenie środowiska | `python3 -m venv .venv` | `python -m venv .venv` |
| aktywacja | `source .venv/bin/activate` | `.venv\Scripts\activate` |
| port | `/dev/cu.usbmodem...` | `COM3`, `COM4`... (Menedżer urządzeń → Porty (COM i LPT)) |
| zmienna z portem | `PORT=/dev/cu...` i potem `$PORT` | nie używaj zmiennej, wpisuj port wprost, np. `COM3` |

Przykład:
```
python wgraj.py modul COM3
mpremote connect COM3 run testy/sprzet/adxl345_test.py
```
- Jeśli PowerShell blokuje aktywację (`running scripts is disabled`), po kroku 3 wybierz `.venv` w VS Code (**Python: Select Interpreter**) i otwórz nowy terminal. VS Code sam aktywuje środowisko.
- Jeśli w Menedżerze urządzeń płytka jest z żółtym wykrzyknikiem, doinstaluj sterownik chipu USB z jej opisu (CH340, CH343 albo CP210x).

## Linux

- Port to `/dev/ttyUSB0` albo `/dev/ttyACM0` (sprawdź: `ls /dev/ttyUSB* /dev/ttyACM*`).
- `Permission denied` przy porcie: `sudo usermod -aG dialout $USER`, potem wyloguj się i zaloguj ponownie.

## Ściąga

```bash
source .venv/bin/activate
PORT=/dev/cu.usbmodemXXXX
python wgraj.py modul $PORT
mpremote connect $PORT run testy/sprzet/<test>.py
mpremote connect $PORT
```
