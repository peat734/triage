#pragma once

#include <Arduino.h>

// LoRa bramki, zgodna z testy/test_zawieszka_lora_v2:
//  odbiera pomiary "TRI;P1;nr;..." i przekazuje je stronie,
//  potwierdza je "TRI;P1;ACK;nr",
//  wysyla komendy z tabletu (KOLOR, DANE, ZNAJDZ) i powtarza je, az zawieszka odpowie "TRI;P1;OK;..."

void loraStart();
void loraObsluga();
