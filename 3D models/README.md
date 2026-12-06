# Obudowy i części drukowane 3D – Triage

Autorka: Alicja Ciepielska (O5) · BEST Hacking League 2026 · zespół Michałki

Wszystkie wymiary w milimetrach. Opis części, ustawienia druku i montaż są w dokumentacji technicznej (rozdz. 4 i 5).

## Zawartość

| Folder | Co jest w środku |
|---|---|
| `druk/` | pliki 3MF gotowe do Bambu Studio (Bambu Lab A1, PLA 0,20 mm Standard) |
| `step/` | wszystkie części w formacie STEP – otwierają się w Fusion, FreeCAD, SolidWorks |
| `fusion/` | skrypt Autodesk Fusion, który buduje obudowy krok po kroku (szkice, wyciągnięcia, parametry) |
| `cad_python/` | opis geometrii w CadQuery (Python) i skrypty sprawdzające kolizje modułów z obudową |
| `schemat_bramki/` | projekt KiCad 7 schematu bramki + PDF |

Nakładki na czujniki (palec, pacha) są w osobnym pliku Fusion `hackaton26`.

## Druk

| Plik | Filament | Podpory | Ułożenie |
|---|---|---|---|
| `zawieszka_pudelko_v3_PLA.3mf`, `bramka_pudelko_PLA.3mf` | PLA | wyłączone | dnem do stołu |
| `zawieszka_pokrywa_v3_PLA.3mf`, `bramka_pokrywa_PLA.3mf` | PLA | drzewiaste, tylko od stołu | wierzchem do stołu |
| `zawieszka_nakladka_LED_TRANSPARENT.3mf` | PLA transparentny | wyłączone | płasko |
| `bramka_podstawka_35st_PLA.3mf` | PLA | wyłączone | na boku |

Złączki: 12 tulejek wtapianych M3 (4 × ø4,5 mm), śruby M3 × 8, 4 nakrętki M3.

## Skrypt Fusion

1. Folder `fusion/` (dokładnie z plikami `Triage_obudowy.py` i `Triage_obudowy.manifest`) skopiuj na komputer i nazwij `Triage_obudowy`.
2. W Fusion: Shift + S → **+** → wskaż folder → **Uruchom**.

## Wersje

- **v3 zawieszki** – otwory USB-C (26 mm od krawędzi płytki) i micro-USB (49 mm) według pomiarów, przyciski przesunięte, wycięcie na kabel czujnika pod pachą.
- **v2** – studnia NFC, dystanse e-papieru, przedłużki przycisków z kołnierzem, maszt anteny.
