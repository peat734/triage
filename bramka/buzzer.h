#pragma once

// Aktywny buzzer bramki na GPIO4 (O3).
// Alarm pogorszenia: szybkie podwojne piski. Popraw czujnik: krotki pisk co 5 s.

// w setup(): ustawia pin i daje krotki pisk na start
void buzzerSetup();

// w loop(): wlacza i wylacza buzzer wedlug stanu pacjentow, szybko wraca
void buzzerObsluga();
