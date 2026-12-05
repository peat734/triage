#pragma once

#include <vector>

#include "CzytnikBrelokow.h"

constexpr uint8_t I2C_SDA = 8;
constexpr uint8_t I2C_SCL = 9;

constexpr uint8_t SPI_SCK = 12;
constexpr uint8_t SPI_MOSI = 11;
constexpr uint8_t SPI_MISO = 13;

constexpr uint8_t RC522_CS = 10;
constexpr uint8_t RC522_RST = 14;

static const std::vector<Brelok> BRELOKI = {
};
