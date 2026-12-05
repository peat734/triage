#pragma once

#include <Arduino.h>

#define TRYB_DEMO 1

constexpr const char* ID_ZAWIESZKI = "P1";

constexpr int PIN_I2C_SDA = 8;
constexpr int PIN_I2C_SCL = 9;

constexpr int PIN_LORA_NSS = 5;
constexpr int PIN_LORA_RST = 6;
constexpr int PIN_LORA_DIO0 = 7;

constexpr int PIN_SPI_SCK = 12;
constexpr int PIN_SPI_MOSI = 11;
constexpr int PIN_SPI_MISO = 13;

constexpr int PIN_EPAPIER_CS = 10;
constexpr int PIN_EPAPIER_DC = 14;
constexpr int PIN_EPAPIER_RST = 42;
constexpr int PIN_EPAPIER_BUSY = 41;

constexpr int PIN_RC522_CS = 15;
constexpr int PIN_RC522_RST = 16;

constexpr int PIN_LED = 4;
constexpr int PIN_BUZZER = 2;
constexpr int PIN_BATERIA = 1;

extern int tetno;
extern int spo2;
extern float temperatura;
extern int wynik;
extern int kodAlarmu;
extern int stanTemp;
extern bool nowyAlarm;

extern char kolor;
extern unsigned long wyciszenieDo;
extern int wynikPrzyWyciszeniu;
extern bool szukanie;
extern String sprawdzil;
extern String imie, miejsce;
