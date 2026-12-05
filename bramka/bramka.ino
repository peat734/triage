#include "lora.h"
#include "strona.h"
#include "oled.h"
#include "buzzer.h"

void setup() {
  Serial.begin(115200);
  loraStart();
  stronaSetup();
  oledSetup();
  buzzerSetup();
}

void loop() {
  loraObsluga();
  stronaObsluga();
  oledObsluga();
  buzzerObsluga();
}
