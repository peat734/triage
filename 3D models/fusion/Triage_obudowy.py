# Triage – obudowy zawieszki i bramki (BHL 2026, zespół Michałki)
# Skrypt Autodesk Fusion: buduje oba projekty od zera jako komponenty z historią operacji.
# Uruchomienie: Narzędzia > Dodatki > Skrypty i dodatki > "+" (Skrypty) > wskaż folder Triage_obudowy > Uruchom.
# Wymiary w mm. Wsp.: x w prawo, y w dół od lewego górnego rogu płytki (w Fusion oś Y odwrócona), z od dna.
import adsk.core, adsk.fusion, traceback

MM = 0.1   # Fusion liczy w cm
NEW = adsk.fusion.FeatureOperations.NewBodyFeatureOperation
JOIN = adsk.fusion.FeatureOperations.JoinFeatureOperation
CUT = adsk.fusion.FeatureOperations.CutFeatureOperation
_design = None
_cur = None          # bryła aktualnie budowanej części
_flat = False        # True = dokument nie pozwala na komponenty -> wszystko w głównym komponencie
_part = ''


def V(mm):
    return adsk.core.ValueInput.createByReal(mm * MM)


def P(x, y, z, dx=0):
    return adsk.core.Point3D.create((x + dx) * MM, -y * MM, z * MM)


def add_param(design, name, mm, comment):
    ups = design.userParameters
    if ups.itemByName(name) is None:
        ups.add(name, adsk.core.ValueInput.createByString(f'{mm} mm'), 'mm', comment)


def val(v):
    """liczba w mm albo nazwa parametru"""
    if isinstance(v, str):
        return _design.userParameters.itemByName(v).value / MM
    return v


def new_comp(root, name):
    global _cur, _flat, _part
    _cur = None; _part = name
    if not _flat:
        try:
            occ = root.occurrences.addNewComponent(adsk.core.Matrix3D.create())
            occ.component.name = name
            return occ.component
        except Exception:
            _flat = True
    return root


def plane_z(C, z):
    if abs(z) < 1e-9:
        return C.xYConstructionPlane
    pi = C.constructionPlanes.createInput()
    pi.setByOffset(C.xYConstructionPlane, V(z))
    return C.constructionPlanes.add(pi)


def only_own(C, ei, op):
    """cięcie/łączenie tylko w bryle tej części (inaczej Fusion tnie też sąsiednie części)"""
    if op == NEW:
        return
    if _cur is not None and _cur.isValid:
        ei.participantBodies = [_cur]
    elif not _flat and C.bRepBodies.count > 0:
        ei.participantBodies = [C.bRepBodies.item(i) for i in range(C.bRepBodies.count)]


def track(feat, op):
    global _cur
    try:
        if feat.bodies.count > 0 and (op == NEW or _cur is None or not _cur.isValid or op != NEW):
            b = feat.bodies.item(0)
            if op == NEW:
                b.name = _part
            if op == NEW or b.name == _part or _cur is None or not _cur.isValid:
                _cur = b
    except Exception:
        pass


def extrude(C, profs, dist, op, name):
    ei = C.features.extrudeFeatures.createInput(profs, op)
    only_own(C, ei, op)
    ei.setOneSideExtent(adsk.fusion.DistanceExtentDefinition.create(dist),
                        adsk.fusion.ExtentDirections.PositiveExtentDirection)
    feat = C.features.extrudeFeatures.add(ei)
    feat.name = name
    track(feat, op)
    return feat


def all_profiles(sk):
    col = adsk.core.ObjectCollection.create()
    for p in sk.profiles:
        col.add(p)
    return col


def box(C, x0, x1, y0, y1, z0, z1, op, name, dx=0):
    z0v, z1v = val(z0), val(z1)
    if isinstance(z0, str):          # "z0" jako parametr = grubosc scianki od dna
        z0v = val(z0)
    sk = C.sketches.add(plane_z(C, z0v))
    sk.name = 'Szkic – ' + name
    a = sk.modelToSketchSpace(P(x0, y0, z0v, dx))
    b = sk.modelToSketchSpace(P(x1, y1, z0v, dx))
    sk.sketchCurves.sketchLines.addTwoPointRectangle(a, b)
    if isinstance(z1, str) and not isinstance(z0, str) and z0v == 0:
        dist = adsk.core.ValueInput.createByString(z1)          # wysokosc sterowana parametrem
    else:
        dist = V(z1v - z0v)
    feat = extrude(C, sk.profiles.item(0), dist, op, name)
    return feat.bodies.item(0) if op == NEW else None


def ring(C, x0, x1, y0, y1, w, z0, z1, name, dx=0):
    sk = C.sketches.add(plane_z(C, z0))
    sk.name = 'Szkic – ' + name
    L = sk.sketchCurves.sketchLines
    L.addTwoPointRectangle(sk.modelToSketchSpace(P(x0, y0, z0, dx)), sk.modelToSketchSpace(P(x1, y1, z0, dx)))
    L.addTwoPointRectangle(sk.modelToSketchSpace(P(x0 + w, y0 + w, z0, dx)), sk.modelToSketchSpace(P(x1 - w, y1 - w, z0, dx)))
    prof = max(sk.profiles, key=lambda p: p.profileLoops.count)
    extrude(C, prof, V(z1 - z0), JOIN, name)


def cyls(C, pts, d, z0, z1, op, name, dx=0):
    d = val(d)
    sk = C.sketches.add(plane_z(C, z0))
    sk.name = 'Szkic – ' + name
    for x, y in pts:
        sk.sketchCurves.sketchCircles.addByCenterRadius(sk.modelToSketchSpace(P(x, y, z0, dx)), d / 2 * MM)
    extrude(C, all_profiles(sk), V(z1 - z0), op, name)


def hole_y(C, x, y, z, d, length, name, dx=0):
    target = -y * MM
    pi = C.constructionPlanes.createInput()
    pi.setByOffset(C.xZConstructionPlane, adsk.core.ValueInput.createByReal(target))
    pl = C.constructionPlanes.add(pi)
    if abs(pl.geometry.origin.y - target) > 1e-6:
        pl.deleteMe()
        pi = C.constructionPlanes.createInput()
        pi.setByOffset(C.xZConstructionPlane, adsk.core.ValueInput.createByReal(-target))
        pl = C.constructionPlanes.add(pi)
    sk = C.sketches.add(pl)
    sk.name = 'Szkic – ' + name
    sk.sketchCurves.sketchCircles.addByCenterRadius(sk.modelToSketchSpace(P(x, y, z, dx)), d / 2 * MM)
    ei = C.features.extrudeFeatures.createInput(sk.profiles.item(0), CUT)
    only_own(C, ei, CUT)
    ei.setSymmetricExtent(V(length), True)
    feat = C.features.extrudeFeatures.add(ei)
    feat.name = name


def hole_x(C, x, y, z, d, length, name, dx=0):
    """otwor poziomy wzdluz osi X (np. zaokraglone dno wyciecia w bocznej scianie)"""
    target = (x + dx) * MM
    pi = C.constructionPlanes.createInput()
    pi.setByOffset(C.yZConstructionPlane, adsk.core.ValueInput.createByReal(target))
    pl = C.constructionPlanes.add(pi)
    if abs(pl.geometry.origin.x - target) > 1e-6:
        pl.deleteMe()
        pi = C.constructionPlanes.createInput()
        pi.setByOffset(C.yZConstructionPlane, adsk.core.ValueInput.createByReal(-target))
        pl = C.constructionPlanes.add(pi)
    sk = C.sketches.add(pl)
    sk.name = 'Szkic – ' + name
    sk.sketchCurves.sketchCircles.addByCenterRadius(sk.modelToSketchSpace(P(x, y, z, dx)), d / 2 * MM)
    ei = C.features.extrudeFeatures.createInput(sk.profiles.item(0), CUT)
    only_own(C, ei, CUT)
    ei.setSymmetricExtent(V(length), True)
    feat = C.features.extrudeFeatures.add(ei)
    feat.name = name


def poly(C, pts, z0, height, op, name, ox=0, oy=0):
    """wielokat w plaszczyznie XY (punkty w mm, wspolrzedne modelu) wyciagniety w gore o height"""
    sk = C.sketches.add(plane_z(C, z0))
    sk.name = 'Szkic – ' + name
    L = sk.sketchCurves.sketchLines
    q = [sk.modelToSketchSpace(adsk.core.Point3D.create((u + ox) * MM, (v + oy) * MM, z0 * MM)) for u, v in pts]
    first = prev = None
    for i in range(len(q)):
        a = prev.endSketchPoint if prev else q[0]
        b = first.startSketchPoint if (i == len(q) - 1 and first) else q[(i + 1) % len(q)]
        ln = L.addByTwoPoints(a, b)
        if first is None:
            first = ln
        prev = ln
    prof = min(sk.profiles, key=lambda p: p.profileLoops.count)
    return extrude(C, prof, V(height), op, name)


def fillet_vertical(C, body, r, name):
    edges = adsk.core.ObjectCollection.create()
    for e in body.edges:
        s, t = e.startVertex.geometry, e.endVertex.geometry
        if abs(s.x - t.x) < 1e-6 and abs(s.y - t.y) < 1e-6 and abs(s.z - t.z) > 1e-6:
            edges.add(e)
    fi = C.features.filletFeatures.createInput()
    try:
        fi.edgeSetInputs.addConstantRadiusEdgeSet(edges, V(r), True)
    except Exception:
        fi.addConstantRadiusEdgeSet(edges, V(r), True)
    feat = C.features.filletFeatures.add(fi)
    feat.name = name


def run(context):
    global _design
    ui = None
    try:
        app = adsk.core.Application.get()
        ui = app.userInterface
        doc = app.documents.add(adsk.core.DocumentTypes.FusionDesignDocumentType)
        design = adsk.fusion.Design.cast(app.activeProduct)
        design.designType = adsk.fusion.DesignTypes.ParametricDesignType
        try:   # nowsze wersje Fusion: projekt hybrydowy pozwala na kilka komponentów
            design.designIntent = adsk.fusion.DesignIntentTypes.HybridDesignIntentType
        except Exception:
            pass
        _design = design
        root = design.rootComponent
        add_param(design, 'scianka', 2.0, 'Grubość ścianek i dna')
        add_param(design, 'tulejka_otwor', 4.2, 'Otwór pod wtapianą tulejkę M3')
        add_param(design, 'wys_zaw', 43.6, 'Wysokość pudełka zawieszki')
        add_param(design, 'wys_bra', 30.5, 'Wysokość pudełka bramki')
        c_zaw = new_comp(root, 'Triage zawieszka – pudełko')
        C = c_zaw; DX = 0
        body = box(C, -3.5, 103.0, -29.5, 126.5, 0, 'wys_zaw', NEW, 'Bryła pudełka', DX)
        fillet_vertical(C, body, 3, 'Zaokrąglenie R3')
        box(C, -1.5, 101.0, -27.5, 124.5, 'scianka', 'wys_zaw', CUT, 'Wnętrze (ścianki 2 mm)', DX)
        cyls(C, [(60, -24.0), (97.5, -24.0), (2.0, 121.0), (97.5, 121.0)], 8, 1.9, 43.6, JOIN, 'Słupki pokrywy ø8', DX)
        cyls(C, [(60, -24.0), (97.5, -24.0), (2.0, 121.0), (97.5, 121.0)], 'tulejka_otwor', 36.6, 44.6, CUT, 'Otwory pod tulejki M3', DX)
        cyls(C, [(2.5, 3.5), (67.5, 3.5), (2.5, 86.5), (67.5, 86.5)], 7, 1.9, 22.0, JOIN, 'Słupki płytki ø7', DX)
        cyls(C, [(2.5, 3.5), (67.5, 3.5), (2.5, 86.5), (67.5, 86.5)], 'tulejka_otwor', 15.0, 23.0, CUT, 'Otwory w słupkach płytki', DX)
        box(C, 73.6, 74.8, 4.0, 79.7, 1.9, 10.0, JOIN, 'Prowadnica koszyka 18650 (L)', DX)
        box(C, 96.3, 97.5, 4.0, 79.7, 1.9, 10.0, JOIN, 'Prowadnica koszyka 18650 (P)', DX)
        box(C, -4.5, -1.4, 18.1, 34.1, 23.1, 34.1, CUT, 'Otwór USB-C ESP32 (v3, zmierzone 26 mm)', DX)
        box(C, -4.5, -1.4, 41.0, 57.0, 23.1, 34.1, CUT, 'Otwór micro-USB FC-75 (v3, zmierzone 49 mm)', DX)
        box(C, 100.9, 104.1, 96.75, 103.25, 34.0, 44.6, CUT, 'Wycięcie na kabel czujnika pod pachę 6,5 mm', DX)
        hole_x(C, 102.5, 100.0, 34.0, 6.5, 4.0, 'Zaokrąglenie dna wycięcia kabla', DX)
        box(C, -4.5, -1.4, 40.0, 60.0, 5.7, 18.3, CUT, 'Otwór przełącznika', DX)
        box(C, 1.5, 10.5, -39.5, -29.4, 0, 36.5, JOIN, 'Blok prowadzący antenę', DX)
        hole_y(C, 6.0, -35.5, 32.0, 6.0, 22, 'Otwór anteny ø6', DX)
        box(C, 68, 88, -39.5, -29.4, 0, 3, JOIN, 'Ucho na smycz', DX)
        box(C, 72, 84, -37.0, -33.0, -1, 4, CUT, 'Otwór ucha', DX)
        C = new_comp(root, 'Triage zawieszka – pokrywa'); DX = 0
        body = box(C, -3.5, 103.0, -29.5, 126.5, 43.6, 45.6, NEW, 'Płyta pokrywy', DX)
        fillet_vertical(C, body, 3, 'Zaokrąglenie R3')
        ring(C, -1.2, 100.7, -27.2, 124.2, 1.2, 40.6, 43.6, 'Kołnierz centrujący', DX)
        cyls(C, [(60, -24.0), (97.5, -24.0), (2.0, 121.0), (97.5, 121.0)], 9, 39.6, 43.6, CUT, 'Wycięcia kołnierza przy słupkach', DX)
        cyls(C, [(60, -24.0), (97.5, -24.0), (2.0, 121.0), (97.5, 121.0)], 3.4, 42.6, 46.6, CUT, 'Otwory na śruby M3', DX)
        cyls(C, [(11.0, 4.5), (96.0, 4.5), (11.0, 37.5), (96.0, 37.5)], 6.0, 41.8, 43.7, JOIN, 'Dystanse e-papieru 1,8 mm', DX)
        cyls(C, [(11.0, 4.5), (96.0, 4.5), (11.0, 37.5), (96.0, 37.5)], 3.4, 40.8, 46.6, CUT, 'Otwory e-papieru 85×33', DX)
        box(C, 16.5, 85.5, 5.5, 36.5, 40.8, 46.6, CUT, 'Okno e-papieru 69×31', DX)
        box(C, 25.8, 81.2, 43.7, 54.3, 42.6, 44.8, CUT, 'Kieszeń listwy LED', DX)
        box(C, 27.0, 80.0, 45.5, 52.5, 42.6, 46.6, CUT, 'Szczelina LED 53×7', DX)
        box(C, 11.75, 58.75, 83.5, 122.5, 29.9, 43.7, JOIN, 'Studnia NFC – ścianki (v3)', DX)
        box(C, 13.25, 57.25, 85.0, 121.0, 31.1, 46.6, CUT, 'Studnia NFC 44×36, dno 1,2 mm', DX)
        cyls(C, [(8.0, 77.0), (61.5, 77.0)], 11, 36.1, 43.7, JOIN, 'Tulejki przycisków ø11 (v3, zmierzone)', DX)
        cyls(C, [(8.0, 77.0), (61.5, 77.0)], 8.6, 33.1, 46.6, CUT, 'Otwory przycisków ø8,6', DX)
        cyls(C, [(29.3, -17.5), (32.8, -17.5), (31.05, -14.469), (27.55, -14.469), (25.8, -17.5), (27.55, -20.531), (31.05, -20.531)], 2.2, 42.6, 46.6, CUT, 'Otwory buzzera', DX)
        c_bra = new_comp(root, 'Triage bramka – pudełko')
        C = c_bra; DX = 160
        body = box(C, -3.5, 105.3, -10.0, 96.0, 0, 'wys_bra', NEW, 'Bryła pudełka', DX)
        fillet_vertical(C, body, 3, 'Zaokrąglenie R3')
        box(C, -1.5, 103.3, -8.0, 94.0, 'scianka', 'wys_bra', CUT, 'Wnętrze (ścianki 2 mm)', DX)
        cyls(C, [(2.0, -4.5), (99.8, -4.5), (2.0, 90.5), (99.8, 90.5)], 8, 1.9, 30.5, JOIN, 'Słupki pokrywy ø8', DX)
        cyls(C, [(2.0, -4.5), (99.8, -4.5), (2.0, 90.5), (99.8, 90.5)], 'tulejka_otwor', 23.5, 31.5, CUT, 'Otwory pod tulejki M3', DX)
        cyls(C, [(3.5, 2.5), (86.5, 2.5), (3.5, 67.5), (86.5, 67.5)], 7, 1.9, 13.0, JOIN, 'Słupki płytki ø7', DX)
        cyls(C, [(3.5, 2.5), (86.5, 2.5), (3.5, 67.5), (86.5, 67.5)], 2.5, 1.5, 14.0, CUT, 'Otwory w słupkach płytki', DX)
        box(C, 14.0, 79.7, 71.1, 72.3, 1.9, 8.0, JOIN, 'Listwa koszyka 18650', DX)
        box(C, 103.2, 106.3, 25.0, 37.0, 16.1, 25.1, CUT, 'Otwór micro-USB FC-75', DX)
        box(C, 103.2, 106.3, 0.7, 20.7, 16.2, 28.8, CUT, 'Otwór przełącznika', DX)
        C = new_comp(root, 'Triage bramka – pokrywa'); DX = 160
        body = box(C, -3.5, 105.3, -10.0, 96.0, 30.5, 32.5, NEW, 'Płyta pokrywy', DX)
        fillet_vertical(C, body, 3, 'Zaokrąglenie R3')
        ring(C, -1.2, 103.0, -7.7, 93.7, 1.2, 27.5, 30.5, 'Kołnierz centrujący', DX)
        cyls(C, [(2.0, -4.5), (99.8, -4.5), (2.0, 90.5), (99.8, 90.5)], 9, 26.5, 30.5, CUT, 'Wycięcia kołnierza przy słupkach', DX)
        box(C, 100.3, 104.3, -0.3, 21.7, 26.5, 30.5, CUT, 'Kołnierz: wycięcie przy przełączniku', DX)
        box(C, 11.0, 88.7, 72.4, 95.0, 26.5, 30.5, CUT, 'Kołnierz: wycięcie nad baterią', DX)
        cyls(C, [(2.0, -4.5), (99.8, -4.5), (2.0, 90.5), (99.8, 90.5)], 3.4, 29.5, 33.5, CUT, 'Otwory na śruby M3', DX)
        box(C, 30.4, 65.6, 8.4, 28.6, 20.8, 30.6, JOIN, 'Koszyczek OLED', DX)
        box(C, 32.0, 64.0, 10.0, 27.0, 19.8, 33.5, CUT, 'Okno OLED 32×17', DX)
        cyls(C, [(25.0, -4.0)], 8.2, 29.5, 33.5, CUT, 'Gniazdo masztu anteny ø8,2', DX)
        cyls(C, [(75.0, 8.0), (75.0, 20.5), (75.0, 33.0)], 11, 27.1, 30.6, JOIN, 'Tulejki przycisków ø11', DX)
        cyls(C, [(75.0, 8.0), (75.0, 20.5), (75.0, 33.0)], 8.6, 24.1, 33.5, CUT, 'Otwory przycisków ø8,6', DX)
        cyls(C, [(13.0, 28.5), (16.5, 28.5), (14.75, 31.531), (11.25, 31.531), (9.5, 28.5), (11.25, 25.469), (14.75, 25.469)], 2.2, 29.5, 33.5, CUT, 'Otwory buzzera', DX)
        C = new_comp(root, 'Triage bramka – maszt anteny'); DX = 160
        cyls(C, [(25.0, -4.0)], 8.0, 30.5, 32.5, NEW, 'Czop masztu', DX)
        cyls(C, [(25.0, -4.0)], 10.0, 32.5, 34.0, JOIN, 'Kołnierz masztu', DX)
        cyls(C, [(25.0, -4.0)], 9.0, 32.5, 47.5, JOIN, 'Rurka masztu', DX)
        cyls(C, [(25.0, -4.0)], 6.0, 29.5, 48.5, CUT, 'Otwór na antenę ø6', DX)
        C = new_comp(root, 'Triage zawieszka – przedłużka przycisku'); DX = 0
        cyls(C, [(8.0, 77.0)], 12.0, 33.1, 34.6, NEW, 'Kołnierz ø12.0', DX)
        cyls(C, [(8.0, 77.0)], 7.8, 34.5, 47.1, JOIN, 'Trzpień ø7,8', DX)
        C = new_comp(root, 'Triage bramka – przedłużka przycisku'); DX = 160
        cyls(C, [(75.0, 8.0)], 10.5, 24.1, 25.6, NEW, 'Kołnierz ø10.5', DX)
        cyls(C, [(75.0, 8.0)], 7.8, 25.5, 34.0, JOIN, 'Trzpień ø7,8', DX)
        C = new_comp(root, 'Triage zawieszka – nakładka LED (PLA transparentne)'); DX = 0
        box(C, 26.0, 81.0, 43.9, 54.1, 43.8, 44.8, NEW, 'Płytka nakładki 55×10,2×1', DX)
        C = new_comp(root, 'Triage bramka – podstawka 35°')
        poly(C, [(0.6596, 0.0), (105.0, 0.0), (105.0, 5.0), (71.4364, 5.0), (71.4364, 47.0182), (10.0, 4.0), (3.1171, 13.8298), (0.6596, 12.1091)], 0, 60, NEW, 'Profil podstawki (skos 35°, rant, stopka)', ox=300)
        poly(C, [(20.1454, 5.0), (66.4364, 5.0), (66.4364, 37.4133)], -1, 62, CUT, 'Odciążenie – okno w ramie', ox=300)
        cyls(C, [(10.0, -4.0)], 2.0, -1, 61, CUT, 'Podcięcie w narożu pod krawędź bramki', 300)
        app.activeViewport.fit()
        ui.messageBox('Triage: obudowy zbudowane.\nZawieszka przy X=0, bramka +160 mm, podstawka bramki +300 mm (leży tak, jak się drukuje).')
    except Exception:
        if ui:
            ui.messageBox('Błąd:\n{}'.format(traceback.format_exc()))
