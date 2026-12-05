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
String stronaAlarmy();          // np. "P4 P7" - alarm pogorszenia (bez czarnych i bez zgubionych)
String stronaPoprawCzujnik();   // np. "P5" - zsuniety klips
String stronaBrakSygnalu();     // np. "P2" - cisza ponad 60 s
