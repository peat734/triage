# Wgrywanie kodu na ESP32-S3: tutorial od zera (PlatformIO)

Działa tak samo na Windowsie, Linuxie i macOS. Kroki **1–3** robisz raz na komputer, krok **4** przy każdym wgrywaniu.

---

## 1. Instalacja (raz na komputer, ok. 15 min)

1. Zainstaluj **VS Code**.
2. W VS Code: zakładka Extensions (`Ctrl+Shift+X` / `Cmd+Shift+X`), wyszukaj **PlatformIO IDE** i zainstaluj.
3. Poczekaj, aż PlatformIO skończy instalację (pasek postępu w prawym dolnym rogu), potem zrestartuj VS Code.

> Pierwsza kompilacja pobiera narzędzia dla ESP32 (ok. 1 GB). Zrób to od razu, a nie tuż przed demem.

## 2. Otwórz projekt

```bash
git clone https://github.com/peat734/triage.git
```
W VS Code: **File → Open Folder → `triage`** (folder, w którym jest `platformio.ini`). PlatformIO sam rozpozna projekt.

## 3. Kabel i port

- Potrzebny jest **kabel USB z przesyłem danych**. Wiele kabli tylko ładuje.
- ESP32-S3 ma dwa gniazda USB-C. Używamy gniazda **UART** (czasem podpisanego **COM**).
- Windows: jeśli w Menedżerze urządzeń płytka ma żółty wykrzyknik, doinstaluj sterownik **CH343** (albo CP210x / CH340, zależnie od chipu obok gniazda).
- Linux: przy `Permission denied` wpisz `sudo usermod -aG dialout $USER`, potem wyloguj się i zaloguj ponownie.

PlatformIO zwykle sam znajduje port. Jeśli trafia w zły (np. gdy podłączone są dwie płytki), kliknij ikonę wtyczki na dolnym pasku (**Set upload/monitor port**) i wybierz właściwy:
- Windows: `COM3`, `COM4`…
- macOS: `/dev/cu.usbmodem...` (nie `Bluetooth-Incoming-Port` ani `debug-console`)
- Linux: `/dev/ttyACM0` albo `/dev/ttyUSB0`

## 4. Wgraj i uruchom

Projekt ma kilka **środowisk (env)**. Każde to osobny program na płytkę:

| Env | Co to jest |
| --- | --- |
| `zawieszka` | program główny zawieszki |
| `bramka` | program główny bramki |
| `test_adxl345` | test akcelerometru |
| `test_rc522` | test czytnika NFC |

Na **dolnym pasku** VS Code:
1. Kliknij nazwę env (np. `Default (triage)`) i wybierz, który program wgrać, np. `env:test_rc522`.
2. **→** (strzałka) kompiluje i wgrywa.
3. **wtyczka** otwiera Serial Monitor, czyli to, co płytka wypisuje.

✓ (ptaszek) tylko kompiluje, bez płytki, i przydaje się do sprawdzenia, czy kod jest poprawny.

To samo z terminala (Terminal → New Terminal w VS Code):
```bash
pio run -e test_rc522 -t upload
pio device monitor
```

---

## Gdy coś nie działa

| Objaw | Co zrobić |
| --- | --- |
| port nie pojawia się na liście | inny kabel, drugie gniazdo na płytce, podłączenie bez huba, sterownik (Windows) |
| `Failed to connect to ESP32-S3` | przytrzymaj **BOOT**, naciśnij i puść **RST**, puść **BOOT**, wgraj ponownie |
| `could not open port` / `port is busy` | zamknij Serial Monitor (kosz w panelu terminala) i inne programy na tym porcie |
| Serial Monitor pusty | naciśnij **RST** na płytce; sprawdź, czy monitor jest na tym samym porcie co wgrywanie |
| `Adresy I2C:` bez żadnego adresu | okablowanie: 3V3, GND, zamienione SDA i SCL |
| `Wersja RC522: 0x00` albo `0xFF` | RC522 nie odpowiada: zasilanie 3V3, GND, zamienione MISO i MOSI |

## Ściąga

```bash
pio run -e <env>                  # tylko kompilacja
pio run -e <env> -t upload        # kompilacja i wgranie
pio device monitor                # podgląd tego, co wypisuje płytka (wyjście: Ctrl+C)
```
