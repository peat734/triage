#include "czujniki.h"

#include <Wire.h>

#include "wspolne.h"

void czujnikiStart() {
  Wire.begin(PIN_I2C_SDA, PIN_I2C_SCL);
}

void czujnikiOdczyt() {
}
