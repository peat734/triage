"""Triage – podstawka bramki: bramka opiera sie dnem o skos, dolna krawedz w rantach.
Profil rysowany w plaszczyznie XY (x = glebokosc, y = wysokosc), wyciagniety na szerokosc W -> gotowe do druku na boku."""
import cadquery as cq, math, os
ALFA = 35.0          # pochylenie bramki od poziomu [deg]
W = 60.0             # szerokosc podstawki (bramka ma 108,8 – boczne gniazda zostaja wolne)
L_SKOS = 75.0        # dlugosc podparcia dna (bramka ma 106)
RANT = 12.0          # wysokosc rantu przy dolnej krawedzi
GR = 5.0             # grubosc scianek ramy
a = math.radians(ALFA); c, s = math.cos(a), math.sin(a)
S = (10.0, 4.0)                                    # naroze: tu staje dolna krawedz bramki
Q = (S[0] - RANT * s, S[1] + RANT * c)             # gora rantu (rant prostopadly do skosu)
Q2 = (Q[0] - 3 * c, Q[1] - 3 * s)                  # rant 3 mm grubosci
A0 = (Q2[0], 0.0)
T = (S[0] + L_SKOS * c, S[1] + L_SKOS * s)
B0 = (T[0], 0.0)
STOPA = 105.0       # stopka z tylu: nacisk na przyciski nie przewroci bramki do tylu
outer = [A0, (STOPA, 0.0), (STOPA, 5.0), (T[0], 5.0), T, S, Q, Q2]
def skos_off(u):   # linia skosu przesunieta o GR w dol (prostopadle)
    return S[1] + math.tan(a) * (u - S[0]) - GR / c
u_r = T[0] - GR
u_l = S[0] + (GR + GR / c - S[1]) / math.tan(a)
inner = [(u_l, GR), (u_r, GR), (u_r, skos_off(u_r))]
prof = cq.Workplane("XY").polyline(outer).close().extrude(W)
prof = prof.edges("|Z").fillet(1.5)
prof = prof.cut(cq.Workplane("XY").polyline(inner).close().extrude(W + 2).translate((0, 0, -1)).edges("|Z").fillet(3))
# podciecie w narozu (ostra krawedz pudelka + nadlew z druku)
prof = prof.cut(cq.Workplane("XY").circle(1.0).extrude(W + 2).translate((S[0], S[1], -1)))
out = "/home/claude/obudowa/bramka_podstawka"
cq.exporters.export(prof, f"{out}/podstawka_bramki.stl", tolerance=0.02, angularTolerance=0.1)
cq.exporters.export(prof, f"{out}/podstawka_bramki.step")
print("wymiary profilu: glebokosc %.1f, wysokosc %.1f, szerokosc %.0f" % (T[0] - A0[0], T[1], W))
# srodek ciezkosci bramki (srodek bryly 106 x 32.5) wzdluz skosu 53 mm, 16 mm nad dnem
cg = (S[0] + 53 * c - 16.25 * s, 0)
print("srodek ciezkosci bramki nad stolem w u=%.1f (podstawa od %.1f do %.1f)" % (cg[0], A0[0], STOPA))
import json; json.dump(dict(S=S, Q=Q, Q2=Q2, T=T, A0=A0, outer=outer, inner=inner, alfa=ALFA), open(f"{out}/geo.json", "w"))
