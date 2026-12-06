#pragma once

#include <Arduino.h>

// Wi-Fi "TRIAGE", serwer HTTP i strona dla tabletu (O3).
// Interfejs dla O2 (lora.cpp / bramka.ino):

// w setup(): uruchamia Wi-Fi i serwer
void stronaSetup();

// w loop(): obsluguje zapytania z tabletu, szybko wraca
void stronaObsluga();

// O2 wywoluje po odebraniu linii z LoRa, np. "TRI;P3;57;92;95;36.6;2;0;80;L1"
void stronaOdebrano(const String& linia, int rssi);

// true, gdy lekarz kliknal cos na tablecie i komenda czeka na wyslanie
bool stronaJestKomenda();

// zwraca najstarsza komende (np. "TRI;P3;KOLOR;R") i usuwa ja z kolejki; "" gdy pusto
String stronaPobierzKomende();

// Stan pacjentow dla OLED-a (i buzzera):
int stronaLiczbaPacjentow();
String stronaAlarmy();          // np. "P4 P7" - alarm pogorszenia, wezwanie lekarza albo SOS (jeszcze nieprzyjete)
String stronaPoprawCzujnik();   // np. "P5" - zsuniety klips
String stronaBrakSygnalu();     // np. "P2" - cisza ponad 60 s

// Jeden pacjent do pokazania na OLED-zie (kopia, zmiany nic nie psuja)
struct PacjentWidok {
  String id;
  String imie;
  String miejsce;
  String sprawdzil;
  int tetno;                  // -1 = brak odczytu
  int spo2;
  float temperatura;          // NAN = brak odczytu
  int wynik;
  int kodAlarmu;              // 0 brak, 1 pogorszenie, 3 popraw czujnik, 4 wezwanie lekarza, 5 SOS
  int bateria;
  char kolor;                 // 'G', 'Y', 'R', 'K', '-' = jeszcze nie nadany
  bool alarm;                 // alarm pogorszenia liczony jak na tablecie
  bool brakSygnalu;
  unsigned long sekundOdSygnalu;
  long sekundOdSprawdzenia;   // -1 = jeszcze nie sprawdzony
};

// pacjent na pozycji "pozycja" w kolejnosci jak na tablecie (0 = najpilniejszy);
// false, gdy nie ma takiej pozycji
bool stronaPacjentWgPilnosci(int pozycja, PacjentWidok& widok);
