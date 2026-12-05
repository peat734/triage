#pragma once

// OLED 1,3" SH1106 na bramce: liczba pacjentow i aktualne alarmy (O3).
// Zapasowy podglad, gdy tablet padnie.

// w setup(): uruchamia I2C i ekran (bez ekranu bramka dziala dalej)
void oledSetup();

// w loop(): co pol sekundy odswieza ekran, szybko wraca
void oledObsluga();
