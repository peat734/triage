"""
Triage – obudowa bramki v1.
Plytka uniwersalna 90 x 70 lezy poziomo (OLED i przyciski do gory), koszyk 18650 pod jej dolna krawedzia.
Wspolrzedne: od lewego GORNEGO rogu plytki, x w prawo, y w dol (mm); z od spodu pudelka.
Pozycje elementow odczytane ze zdjec (+-2 mm), wysokosci z pomiarow i zdjec – wszystko w sekcji WYMIARY.
"""
import math
import cadquery as cq

# ---------------- WYMIARY ----------------
SC = 2.0                 # scianki i dno
POD_PLYTKA = 11.0        # luty i nozki pod plytka do 10 mm (zmierzone) + 1 mm luzu
PLYTKA = 1.6
Z_PLYTKA = SC + POD_PLYTKA            # spod plytki
B = Z_PLYTKA + PLYTKA                 # gora plytki
Z_GORA = 30.5            # spod pokrywy: buzzer 14 mm nad plytka (zmierzone) + luz
POKR = 2.0
INS = 4.2                # otwor pod tulejke M3

WX0, WX1 = -1.5, 103.3   # prawa sciana tuz przy gniezdzie micro-USB (wystaje 13 mm za plytke)
WY0, WY1 = -8.0, 94.0    # wnetrze: gora (wyjscie anteny) / dol (koszyk)

OTW_PLYTKI = [(3.5, 2.5), (86.5, 2.5), (3.5, 67.5), (86.5, 67.5)]     # rozstaw 83 x 65
SLUPKI_POKR = [(2.0, -4.5), (99.8, -4.5), (2.0, 90.5), (99.8, 90.5)]

# prawa sciana: (srodek y, srodek z, szer, wys)
MICRO_USB = (31.0, B + 6.0, 12.0, 9.0)        # FC-75: y 31, srodek 6 mm nad plytka (zmierzone)
PRZELACZNIK = (10.7, 22.5, 20.0, 12.6)        # przelacznik wpinany w sciane: y ok. 10,7, nad plytka, korpus 12 mm

BATERIA = (12.0, 87.7, 72.4, 93.5)            # x0, x1, y0, y1 koszyka (lezy na dnie)

# pokrywa
OLED_OKNO = (48.0, 18.5, 32.0, 17.0)          # swiecace pole od x 33, y 11 (zmierzone), 30 x 15
OLED_SZKLO = B + 5.0                          # gora szybki OLED
PRZYCISKI = [(75.0, 8.0), (75.0, 20.5), (75.0, 33.0)]   # zmierzone: x 75, y 8 / 22 / 33
PRZ_GORA = B + 9.5                            # gora nakladki przycisku
BUZZER = (13.0, 28.5)
ANTENA = (25.0, -4.0, 6.0, 15.0)              # x, y, srednica otworu, wysokosc masztu


def bx(x0, x1, y0, y1, z0, z1):
    return (cq.Workplane("XY").box(x1 - x0, y1 - y0, z1 - z0, centered=False)
            .translate((x0, -y1, z0)))


def cyl(x, y, d, z0, z1):
    return cq.Workplane("XY").circle(d / 2).extrude(z1 - z0).translate((x, -y, z0))


def pudelko():
    t = bx(WX0 - SC, WX1 + SC, WY0 - SC, WY1 + SC, 0, Z_GORA).edges("|Z").fillet(3)
    t = t.cut(bx(WX0, WX1, WY0, WY1, SC, Z_GORA + 5))
    for x, y in SLUPKI_POKR:
        t = t.union(cyl(x, y, 8, SC - 0.1, Z_GORA)).cut(cyl(x, y, INS, Z_GORA - 7, Z_GORA + 1))
    for x, y in OTW_PLYTKI:
        t = t.union(cyl(x, y, 7, SC - 0.1, Z_PLYTKA))
        t = t.cut(cyl(x, y, 2.5, SC - 0.5, Z_PLYTKA + 1))      # otwor na wkret / kolek
    # koszyk: oparty o dolna sciane, listwa od strony plytki
    bx0, bx1, by0, by1 = BATERIA
    t = t.union(bx(bx0 + 2, bx1 - 8, by0 - 1.3, by0 - 0.1, SC - 0.1, SC + 6))
    # otwory w prawej scianie
    for yc, zc, w, h in (MICRO_USB, PRZELACZNIK):
        t = t.cut(bx(WX1 - 0.1, WX1 + SC + 1, yc - w / 2, yc + w / 2, zc - h / 2, zc + h / 2))
    return t


def pokrywa():
    z0, z1 = Z_GORA, Z_GORA + POKR
    p = bx(WX0 - SC, WX1 + SC, WY0 - SC, WY1 + SC, z0, z1).edges("|Z").fillet(3)
    lip = (bx(WX0 + 0.3, WX1 - 0.3, WY0 + 0.3, WY1 - 0.3, z0 - 3, z0)
           .cut(bx(WX0 + 1.5, WX1 - 1.5, WY0 + 1.5, WY1 - 1.5, z0 - 4, z0 + 1)))
    for x, y in SLUPKI_POKR:
        lip = lip.cut(cyl(x, y, 9, z0 - 4, z0 + 1))
    # przelacznik wchodzi od boku az pod pokrywe -> wyciecie w kolnierzu
    yc, zc, w, h = PRZELACZNIK
    lip = lip.cut(bx(WX1 - 3, WX1 + 1, yc - w / 2 - 1, yc + w / 2 + 1, z0 - 4, z0 + 1))
    # nad koszykiem baterii (stoi przy dolnej scianie) bez kolnierza
    bx0, bx1, by0, by1 = BATERIA
    lip = lip.cut(bx(bx0 - 1, bx1 + 1, by0, WY1 + 1, z0 - 4, z0 + 1))
    p = p.union(lip)
    for x, y in SLUPKI_POKR:
        p = p.cut(cyl(x, y, 3.4, z0 - 1, z1 + 1))
    # OLED: okno w "koszyczku", ktory schodzi do 1,2 mm nad szybke
    ox, oy, ow, oh = OLED_OKNO
    dol = OLED_SZKLO + 1.2
    p = p.union(bx(ox - ow / 2 - 1.6, ox + ow / 2 + 1.6, oy - oh / 2 - 1.6, oy + oh / 2 + 1.6, dol, z0 + 0.1))
    p = p.cut(bx(ox - ow / 2, ox + ow / 2, oy - oh / 2, oy + oh / 2, dol - 1, z1 + 1))
    # przyciski: tulejki prowadzace przedluzki
    for x, y in PRZYCISKI:
        p = p.union(cyl(x, y, 11, PRZ_GORA + 3.0, z0 + 0.1))
        p = p.cut(cyl(x, y, 8.6, PRZ_GORA, z1 + 1))
    # buzzer
    bxc, byc = BUZZER
    for x, y in [(bxc, byc)] + [(bxc + 3.5 * math.cos(a * math.pi / 3), byc + 3.5 * math.sin(a * math.pi / 3))
                                for a in range(6)]:
        p = p.cut(cyl(x, y, 2.2, z0 - 1, z1 + 1))
    # antena: maszt na pokrywie, antena stoi pionowo
    ax, ay, ad, ah = ANTENA
    p = p.cut(cyl(ax, ay, 8.2, z0 - 1, z1 + 1))          # gniazdo na osobny maszt anteny
    # napis
    p = p.cut(cq.Workplane("XY", origin=(48, -48, z1 - 0.6))
              .text("TRIAGE", 7, 1.0, kind="bold", halign="center", valign="center"))
    return p


def maszt():
    # osobny maszt: czop 8 mm w pokrywe + rurka 15 mm, antena w srodku (otwor 6 mm)
    ax, ay, ad, ah = ANTENA
    m = cyl(0, 0, 8.0, 0, POKR).union(cyl(0, 0, ad + 4.0, POKR, POKR + 1.5)).union(cyl(0, 0, ad + 3.0, POKR, POKR + ah))
    return m.cut(cyl(0, 0, ad, -1, POKR + ah + 1))


def przedluzka():
    dl = (Z_GORA + POKR + 1.5) - PRZ_GORA
    return cyl(0, 0, 10.5, 0, 1.5).union(cyl(0, 0, 7.8, 1.4, dl))


if __name__ == "__main__":
    import os
    out = "/home/claude/obudowa/bramka_v2"
    os.makedirs(out, exist_ok=True)
    t, p, e, m = pudelko(), pokrywa(), przedluzka(), maszt()
    cq.exporters.export(m, f"{out}/maszt_anteny.stl", tolerance=0.02, angularTolerance=0.1)
    for n, s in (("pudelko", t), ("pokrywa", p), ("przedluzka_przycisku", e), ("maszt_anteny", m)):
        cq.exporters.export(s, f"{out}/{n}.step")
    cq.exporters.export(t, f"{out}/pudelko.stl", tolerance=0.02, angularTolerance=0.1)
    cq.exporters.export(p, f"{out}/pokrywa_zlozona.stl", tolerance=0.02, angularTolerance=0.1)
    pd = p.rotate((0, 0, 0), (1, 0, 0), 180).translate((0, 0, Z_GORA + POKR))
    cq.exporters.export(pd, f"{out}/pokrywa_do_druku.stl", tolerance=0.02, angularTolerance=0.1)
    cq.exporters.export(e, f"{out}/przedluzka_przycisku.stl", tolerance=0.02, angularTolerance=0.1)
    print("wymiary zewn.", WX1 - WX0 + 2 * SC, WY1 - WY0 + 2 * SC, Z_GORA + POKR)
