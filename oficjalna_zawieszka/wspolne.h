#pragma once

#include <Arduino.h>

#define TRYB_DEMO 1

constexpr const char* ID_ZAWIESZKI = "P1";

#if CONFIG_IDF_TARGET_ESP32S3

constexpr int PIN_I2C_TEMP_SDA = 8;
constexpr int PIN_I2C_TEMP_SCL = 9;
constexpr int PIN_I2C_PULS_SDA = 17;
constexpr int PIN_I2C_PULS_SCL = 18;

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
constexpr int PIN_PRZYCISK_1 = 21;
constexpr int PIN_PRZYCISK_2 = 40;

#else

constexpr int PIN_I2C_TEMP_SDA = 21;
constexpr int PIN_I2C_TEMP_SCL = 22;
constexpr int PIN_I2C_PULS_SDA = 5;
constexpr int PIN_I2C_PULS_SCL = 18;

constexpr int PIN_LORA_NSS = 25;
constexpr int PIN_LORA_RST = 26;
constexpr int PIN_LORA_DIO0 = 35;

constexpr int PIN_SPI_SCK = 14;
constexpr int PIN_SPI_MOSI = 23;
constexpr int PIN_SPI_MISO = 19;

constexpr int PIN_EPAPIER_CS = 32;
constexpr int PIN_EPAPIER_DC = 33;
constexpr int PIN_EPAPIER_RST = 27;
constexpr int PIN_EPAPIER_BUSY = 34;

constexpr int PIN_RC522_CS = 15;
constexpr int PIN_RC522_RST = 16;

constexpr int PIN_LED = 4;
constexpr int PIN_BUZZER = 2;
constexpr int PIN_BATERIA = 36;
constexpr int PIN_PRZYCISK_1 = -1;
constexpr int PIN_PRZYCISK_2 = -1;

#endif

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

constexpr int WEZWANIE_BRAK = 0;
constexpr int WEZWANIE_LEKARZ = 1;
constexpr int WEZWANIE_SOS = 2;

constexpr int KOD_ALARMU_WEZWANIE = 4;
constexpr int KOD_ALARMU_SOS = 5;

extern int wezwanie;
extern bool noweWezwanie;
extern bool wezwanieDotarlo;
