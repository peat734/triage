import cadquery as cq, importlib, sys
sys.path.insert(0, '.')
Z = importlib.import_module('zawieszka_v2')
bx, cyl = Z.bx, Z.cyl
B = Z.Z_PLYTKA + Z.PLYTKA            # gora zielonej plytki = 23.6
t = Z.pudelko(); p = Z.pokrywa()
z0 = Z.Z_GORA
czesci = {
 'plytka 70x90':        bx(0, 70, 0, 90, Z.Z_PLYTKA, B),
 'ESP32 (9 mm)':        bx(0.5, 64.3, 7, 32, B, B + 9.0),
 'Ra-02 z adapterem':   bx(3, 19, -24, 0, B, B + 9),
 'buzzer (12,3+2,5)':   bx(22, 35, -25, 2, B, B + 14.8),
 'FC-75 / TP4056':      bx(-1, 22.6, 33, 51, B, B + 7),
 'przetwornica':        bx(34, 65, 35, 53, B, B + 9),
 'RC522':               bx(15.5, 55.5, 62, 122, B + Z.RC522_GORA - 2.6, B + Z.RC522_GORA),
 'przycisk L':          bx(1, 13, 65, 77, B, B + 9.5),
 'przycisk P':          bx(55, 67, 65, 77, B, B + 9.5),
 'koszyk 18650':        bx(75, 96.1, 4, 79.7, Z.SC, Z.SC + 20.4),
 'przelacznik (cialo)': bx(-1.4, 18, 41, 59, 6.0, 18.0),
 'e-papier (szyba+PCB+slupki)': bx(9, 98, 2, 40, z0 - Z.EPD_DYST - 1.6 - 6.0, z0 - Z.EPD_DYST + 1.4),
 'e-papier tasma FPC':  bx(98, 99, 8, 32, z0 - Z.EPD_DYST - 1.6, z0 - Z.EPD_DYST),
 'e-papier zlacze+kable': bx(4, 9, 10, 30, z0 - Z.EPD_DYST - 1.6 - 6, z0 - Z.EPD_DYST - 1.6),
 'listwa LED':          bx(26.4, 80.6, 44, 54, z0 + 1.2 - 3.07, z0 + 1.2),
 'kolnierz przedluzki L': cyl(7, 71, 12, Z.PRZ_GORA, Z.PRZ_GORA + 1.5),
 'kolnierz przedluzki P': cyl(61, 71, 12, Z.PRZ_GORA, Z.PRZ_GORA + 1.5),
}
def vol(a, b):
    try:
        return a.intersect(b).val().Volume()
    except Exception:
        return 0.0
print('--- z obudowa (pudelko / pokrywa), mm3 ---')
for n, c in czesci.items():
    print(f'{n:32s} pudelko {vol(c,t):7.1f}   pokrywa {vol(c,p):7.1f}')
print('--- czesci miedzy soba ---')
ks = list(czesci)
for i in range(len(ks)):
    for j in range(i + 1, len(ks)):
        if 'plytka' in (ks[i] + ks[j]) and ('koszyk' not in ks[i] + ks[j]) and ('przelacznik' not in ks[i]+ks[j]) and ('e-papier' not in ks[i]+ks[j]):
            continue
        v = vol(czesci[ks[i]], czesci[ks[j]])
        if v > 0.01:
            print(f'{ks[i]} x {ks[j]}: {v:.1f}')
# odstepy kluczowe
print('NFC: dno strefy (spod)', round(z0 - Z.NFC_ZAGL, 2), 'gora RC522', round(B + Z.RC522_GORA, 2),
      'brelok -> RC522 =', round((z0 - Z.NFC_ZAGL + 1.2) - (B + Z.RC522_GORA), 2), 'mm')
print('e-papier slupki dol', round(z0 - Z.EPD_DYST - 1.6 - 6, 2), 'ESP gora', B + 9.0)
