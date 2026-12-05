#include "lora.h"
#include "strona.h"
#include "oled.h"

void setup() {
  Serial.begin(115200);
  loraStart();
  stronaSetup();
  oledSetup();
}

void loop() {
  loraObsluga();
  stronaObsluga();
  oledObsluga();
}
