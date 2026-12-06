import cadquery as cq, importlib, sys
sys.path.insert(0, '.')
Z = importlib.import_module('bramka_v2')
bx, cyl, B = Z.bx, Z.cyl, Z.B
t = Z.pudelko(); p = Z.pokrywa(); z0 = Z.Z_GORA
cz = {
 'plytka 90x70': bx(0, 90, 0, 70, Z.Z_PLYTKA, B),
 'Ra-02 + adapter': bx(4, 26.5, 1, 21, B, B + 9),
 'OLED (szybka)': bx(30.5, 65.5, 5, 37, B, Z.OLED_SZKLO),
 'buzzer': bx(4.5, 22.5, 21, 36, B, B + 14.0),
 'ESP32': bx(3.6, 68, 39, 66.6, B, B + 9),
 'przyciski': bx(69, 81, 2, 39, B, Z.PRZ_GORA),
 'FC-75 (uniesiona)': bx(81.5, 103.0, 25, 37, B, B + 9),
 'przetwornica (uniesiona)': bx(85.5, 101.0, 38, 64, B, B + 12),
 'przelacznik (korpus 22 mm w glab)': bx(81.3, 103.2, 1.2, 20.2, 16.5, 28.5),
 'koszyk 18650': bx(12, 87.7, 72.4, 93.5, Z.SC, Z.SC + 20.4),
}
for i, (x, y) in enumerate(Z.PRZYCISKI):
    cz[f'kolnierz przedluzki {i+1}'] = cyl(x, y, 10.5, Z.PRZ_GORA, Z.PRZ_GORA + 1.5)
def vol(a, b):
    try: return a.intersect(b).val().Volume()
    except Exception: return 0.0
for n, c in cz.items():
    print(f'{n:28s} pudelko {vol(c,t):6.1f}  pokrywa {vol(c,p):6.1f}')
print('OLED: spod okna', round(Z.OLED_SZKLO + 1.2, 1), 'szybka', Z.OLED_SZKLO, '| buzzer gora', B + 14.8, 'pokrywa od', z0)

print('nozki pod plytka: spod plytki', Z.Z_PLYTKA, '-> 10 mm nozek konczy sie na', Z.Z_PLYTKA-10, 'dno od', Z.SC)
for i in range(3):
    for j in range(i+1,3):
        print('kolnierze',i+1,j+1, round(vol(cz[f"kolnierz przedluzki {i+1}"],cz[f"kolnierz przedluzki {j+1}"]),2))
