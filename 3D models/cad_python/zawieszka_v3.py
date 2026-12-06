"""
Triage – obudowa zawieszki v1 (plytka uniwersalna 70 x 90).
Uklad wspolrzednych: od lewego GORNEGO rogu plytki, x w prawo, y w dol (mm).
Z od spodu pudelka. Plytka lezy 20 mm nad dnem (miejsce na kable pod spodem).

Wszystkie liczby w sekcji WYMIARY – zmien i uruchom ponownie.
"""
import cadquery as cq

# ---------------- WYMIARY ----------------
SC = 2.0            # scianki i dno
KABLE = 20.0        # miejsce na kable pod plytka
PLYTKA = 1.6
NAD = 20.0          # miejsce nad plytka do pokrywy
INS = 4.2           # otwor pod wtapiana tulejke M3
# wnetrze (wspolrzedne plytki)
WX0, WX1 = -1.5, 101.0     # lewo / prawo (bateria z prawej)
WY0, WY1 = -27.5, 124.5    # gora (Ra-02, buzzer) / dol (NFC)

Z_PLYTKA = SC + KABLE                  # spod plytki
Z_GORA = Z_PLYTKA + PLYTKA + NAD       # spod pokrywy = gora pudelka
POKR = 2.0

OTW_PLYTKI = [(2.5, 3.5), (67.5, 3.5), (2.5, 86.5), (67.5, 86.5)]   # rozstaw 65 x 83
SLUPKI_POKR = [(60, -24.0), (97.5, -24.0), (2.0, 121.0), (97.5, 121.0)]

# lewa sciana: (srodek y, srodek z, szer, wys)
USB_C_ESP = (26.1, 28.6, 16.0, 11.0)      # v3: zmierzone 26,1 od krawedzi plytki; wyzszy otwor na wtyczke
MICRO_USB_TP = (49.0, 28.6, 16.0, 11.0)   # v3: zmierzone 49 od krawedzi plytki, ta sama wysokosc co USB-C
PRZELACZNIK = (50.0, 12.0, 20.0, 12.6)   # przelacznik 21x15 (ramka), korpus 12 mm wysoki

KABEL_PACHA = (100.0, 6.5, 34.0)          # prawa sciana: srodek y, szerokosc, dno wyciecia (otwarte od gory)
ANTENA = (6.0, 32.0, 6.0)                # x, z, srednica otworu w gornej scianie
BATERIA = (75.0, 96.1, 4.0, 79.7)        # x0, x1, y0, y1 koszyka

# pokrywa
EPD = (9.0, 2.0)                         # lewy gorny rog plytki e-papieru (zlacze z lewej)
EPD_OTW = [(2.0, 2.5), (87.0, 2.5), (2.0, 35.5), (87.0, 35.5)]
EPD_OKNO = (7.5, 3.5, 69.0, 31.0)
LED_SRODEK = (53.5, 49.0)
LED_KIESZEN = (55.4, 10.6)
LED_SZCZ = (53.0, 7.0)
PRZYCISKI = [(8.0, 77.0), (61.5, 77.0)]   # v3: zmierzone (8 od krawedzi USB, 13 od krawedzi NFC plytki 90 mm)
PRZ_GORA = Z_PLYTKA + PLYTKA + 9.5       # gora nakladki przycisku
NFC_SRODEK = (35.25, 103.0)               # v3: studnia skrocona od strony przyciskow
NFC_POLE = (44.0, 36.0)                   # v3: brelok 40x31 dalej sie miesci
RC522_GORA = 4.8                         # gora plytki RC522 nad zielona plytka (zmierzone)
NFC_ZAGL = (Z_PLYTKA + PLYTKA + NAD) - (Z_PLYTKA + PLYTKA + RC522_GORA + 1.5)  # dno strefy NFC 1,5 mm nad czytnikiem
BUZZER = (29.3, -17.5)
EPD_DYST = 1.8                           # odstep plytki e-papieru od pokrywy (szyba ok. 1,4 mm + luz)


def bx(x0, x1, y0, y1, z0, z1):
    return (cq.Workplane("XY").box(x1 - x0, y1 - y0, z1 - z0, centered=False)
            .translate((x0, -y1, z0)))


def cyl(x, y, d, z0, z1):
    return cq.Workplane("XY").circle(d / 2).extrude(z1 - z0).translate((x, -y, z0))


def pudelko():
    t = bx(WX0 - SC, WX1 + SC, WY0 - SC, WY1 + SC, 0, Z_GORA).edges("|Z").fillet(3)
    t = t.cut(bx(WX0, WX1, WY0, WY1, SC, Z_GORA + 5))
    # slupki pod sruby pokrywy
    for x, y in SLUPKI_POKR:
        t = t.union(cyl(x, y, 8, SC - 0.1, Z_GORA)).cut(cyl(x, y, INS, Z_GORA - 7, Z_GORA + 1))
    # slupki pod plytke
    for x, y in OTW_PLYTKI:
        t = t.union(cyl(x, y, 7, SC - 0.1, Z_PLYTKA)).cut(cyl(x, y, INS, Z_PLYTKA - 7, Z_PLYTKA + 1))
    # prowadnice koszyka baterii
    bx0, bx1, by0, by1 = BATERIA
    for x in (bx0 - 1.4, bx1 + 0.2):
        t = t.union(bx(x, x + 1.2, by0, by1, SC - 0.1, SC + 8))
    # otwory w lewej scianie
    for yc, zc, w, h in (USB_C_ESP, MICRO_USB_TP, PRZELACZNIK):
        t = t.cut(bx(WX0 - SC - 1, WX0 + 0.1, yc - w / 2, yc + w / 2, zc - h / 2, zc + h / 2))
    # wyjscie kabla czujnika pod pache: wyciecie U w prawej scianie, otwarte od gory
    ky, kw, kz = KABEL_PACHA
    t = t.cut(bx(WX1 - 0.1, WX1 + SC + 1, ky - kw / 2, ky + kw / 2, kz, Z_GORA + 1))
    t = t.cut(cq.Workplane("XY").add(cq.Solid.makeCylinder(
        kw / 2, SC + 1.2, cq.Vector(WX1 - 0.1, -ky, kz), cq.Vector(1, 0, 0))))
    # wyjscie anteny (gorna sciana) z blokiem, ktory ja prowadzi
    ax, az, ad = ANTENA
    t = t.union(bx(ax - 4.5, ax + 4.5, WY0 - SC - 10, WY0 - SC + 0.1, 0, az + 4.5))
    t = t.cut(cq.Workplane("XY").add(cq.Solid.makeCylinder(
        ad / 2, 20, cq.Vector(ax, -(WY0 + 2), az), cq.Vector(0, 1, 0))))
    # ucho na smycz
    t = t.union(bx(68, 88, WY0 - SC - 10, WY0 - SC + 0.1, 0, 3).edges("|Z").fillet(2))
    t = t.cut(bx(72, 84, WY0 - SC - 7.5, WY0 - SC - 3.5, -1, 4))
    return t


def pokrywa():
    z0, z1 = Z_GORA, Z_GORA + POKR
    p = bx(WX0 - SC, WX1 + SC, WY0 - SC, WY1 + SC, z0, z1).edges("|Z").fillet(3)
    # kolnierz od spodu, zeby pokrywa nie jezdzila
    lip = (bx(WX0 + 0.3, WX1 - 0.3, WY0 + 0.3, WY1 - 0.3, z0 - 3, z0)
           .cut(bx(WX0 + 1.5, WX1 - 1.5, WY0 + 1.5, WY1 - 1.5, z0 - 4, z0 + 1)))
    for x, y in SLUPKI_POKR:
        lip = lip.cut(cyl(x, y, 9, z0 - 4, z0 + 1))
    p = p.union(lip)
    for x, y in SLUPKI_POKR:
        p = p.cut(cyl(x, y, 3.4, z0 - 1, z1 + 1))
    # e-papier: pierscienie dystansowe + otwory na sruby + okno
    ex, ey = EPD
    for hx, hy in EPD_OTW:
        p = p.union(cyl(ex + hx, ey + hy, 6.0, z0 - EPD_DYST, z0 + 0.1))
        p = p.cut(cyl(ex + hx, ey + hy, 3.4, z0 - 2, z1 + 1))
    ox, oy, ow, oh = EPD_OKNO
    p = p.cut(bx(ex + ox, ex + ox + ow, ey + oy, ey + oy + oh, z0 - 2, z1 + 1))
    # LED: kieszen od spodu + szczelina na wylot (na przezroczysta nakladke)
    lx, ly = LED_SRODEK
    kw, kh = LED_KIESZEN
    sw, sh = LED_SZCZ
    p = p.cut(bx(lx - kw / 2, lx + kw / 2, ly - kh / 2, ly + kh / 2, z0 - 1, z0 + 1.2))
    p = p.cut(bx(lx - sw / 2, lx + sw / 2, ly - sh / 2, ly + sh / 2, z0 - 1, z1 + 1))
    # przyciski: tulejki prowadzace przedluzki
    for x, y in PRZYCISKI:
        p = p.union(cyl(x, y, 11, PRZ_GORA + 3.0, z0 + 0.1))
        p = p.cut(cyl(x, y, 8.6, PRZ_GORA, z1 + 1))
    # strefa NFC wpuszczona w dol, blizej czytnika
    nx, ny = NFC_SRODEK
    nw, nh = NFC_POLE
    p = p.union(bx(nx - nw / 2 - 1.5, nx + nw / 2 + 1.5, ny - nh / 2 - 1.5, ny + nh / 2 + 1.5,
                   z0 - NFC_ZAGL, z0 + 0.1))
    p = p.cut(bx(nx - nw / 2, nx + nw / 2, ny - nh / 2, ny + nh / 2, z0 - NFC_ZAGL + 1.2, z1 + 1))
    # otworki nad buzzerem
    import math
    bxc, byc = BUZZER
    pts = [(bxc, byc)] + [(bxc + 3.5 * math.cos(a * math.pi / 3), byc + 3.5 * math.sin(a * math.pi / 3))
                          for a in range(6)]
    for x, y in pts:
        p = p.cut(cyl(x, y, 2.2, z0 - 1, z1 + 1))
    # napis
    p = p.cut(cq.Workplane("XY", origin=(79, -108, z1 - 0.6))
              .text("TRIAGE", 6, 1.0, kind="bold", halign="center", valign="center"))
    return p


def przedluzka():
    # kolnierz 12 mm: dociska przycisk nawet przy przesunieciu o 2 mm
    return cyl(0, 0, 12, 0, 1.5).union(cyl(0, 0, 7.8, 1.4, 14.0))


if __name__ == "__main__":
    import os
    out = "/home/claude/obudowa/zawieszka_v3"
    os.makedirs(out, exist_ok=True)
    t = pudelko()
    p = pokrywa()
    cq.exporters.export(t, f"{out}/pudelko.step")
    cq.exporters.export(p, f"{out}/pokrywa.step")
    cq.exporters.export(t, f"{out}/pudelko.stl", tolerance=0.02, angularTolerance=0.1)
    # pokrywa do druku: gora na stole
    pd = p.rotate((0, 0, 0), (1, 0, 0), 180).translate((0, 0, Z_GORA + POKR))
    cq.exporters.export(pd, f"{out}/pokrywa_do_druku.stl", tolerance=0.02, angularTolerance=0.1)
    cq.exporters.export(p, f"{out}/pokrywa_zlozona.stl", tolerance=0.02, angularTolerance=0.1)
    pr = przedluzka()
    cq.exporters.export(pr, f"{out}/przedluzka_przycisku.stl", tolerance=0.02, angularTolerance=0.1)
    cq.exporters.export(pr, f"{out}/przedluzka_przycisku.step")
    print("Z_GORA", Z_GORA, "wymiary zewn.", WX1 - WX0 + 2 * SC, WY1 - WY0 + 2 * SC, Z_GORA + POKR)
