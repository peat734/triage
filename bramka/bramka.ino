#include "lora.h"
#include "strona.h"

void setup() {
  Serial.begin(115200);
  loraStart();
  stronaStart();
}

void loop() {
  loraObsluga();
  stronaObsluga();
}
