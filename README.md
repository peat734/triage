# BHL12 - triage
Projekt drużyny Michałki.

## Struktura repo (Arduino IDE)

Jeden folder = jeden program. Otwierasz plik `.ino`, a Arduino IDE pokazuje pozostałe pliki z folderu jako zakładki.

```
zawieszka/
  zawieszka.ino         setup() i loop(), definicje wspólnych zmiennych   (O1 scala)
  wspolne.h             wspólne zmienne (extern) i wszystkie piny
  czujniki.h/.cpp       MAX30102, TMP117, wynik ryzyka, alarm            (O1)
  lora.h/.cpp           wysyłanie i odbieranie przez Ra-02 (SX1278)       (O2)
  ekran.h/.cpp          e-papier                                          (O4)
  nfc.h/.cpp            czytnik RC522 i breloki                           (O4)
  ledbuzzer.h/.cpp      diody i dźwięk                                    (O4)
bramka/
  bramka.ino            setup() i loop()                                  (O2 scala)
  lora.h/.cpp           odbiór, potwierdzenia, komendy                    (O2)
  strona.h/.cpp         Wi-Fi TRIAGE, serwer, strona dla tabletu          (O3)
  oled.h/.cpp           OLED 1,3" SH1106: liczba pacjentow i alarmy        (O3)
  buzzer.h/.cpp         aktywny buzzer bramki (GPIO4) przy alarmach        (O3)
testy/
  test_<nazwa>/         samodzielny szkic do sprawdzenia jednej części sprzętu
```

## Ustawienia Arduino IDE

- Pakiet płytek **esp32** (Espressif), płytka **ESP32S3 Dev Module**.
- **Tools → USB CDC On Boot: Enabled**, wtedy Serial Monitor działa przez gniazdo **USB** płytki.
- Biblioteki (Library Manager): SparkFun MAX3010x Pulse and Proximity Sensor Library, SparkFun TMP117, GxEPD2, MFRC522 (miguelbalboa), Adafruit NeoPixel, LoRa (Sandeep Mistry), Adafruit SH110X (OLED bramki).

## Zasady

- Każdy pisze w swojej parze plików `.h` + `.cpp`. Wspólne dane tylko przez zmienne z `wspolne.h`.
- Piny tylko w `wspolne.h`.
- Żadnego `delay()` w zawieszce i bramce, tylko `millis()`. Każda funkcja w `loop()` robi swoje szybko i wraca.
- Używamy `.cpp`, nie `.c`.
- Bez komentarzy w kodzie, nazwy po polsku bez ogonków.
- Nowa biblioteka: mówimy reszcie zespołu, żeby wszyscy ją zainstalowali.
