"""Writes the files of the case: STL (as they print), STEP (put together), one 3MF plate, and the board in its case as STEP.
Run through `python case.py board.step --files DIR`. With --meshes DIR it writes the parts as they sit in the light instead."""

import os
import struct
import zipfile

import cadquery as cq
from OCP.STEPCAFControl import STEPCAFControl_Reader, STEPCAFControl_Writer
from OCP.STEPControl import STEPControl_StepModelType
from OCP.TCollection import TCollection_ExtendedString
from OCP.TDataStd import TDataStd_Name
from OCP.TDF import TDF_LabelSequence
from OCP.TDocStd import TDocStd_Document
from OCP.TopLoc import TopLoc_Location
from OCP.XCAFDoc import XCAFDoc_ColorType, XCAFDoc_DocumentTool

import case as c

HERE = os.path.dirname(os.path.abspath(__file__))
PLATE = {"base": (80, 85), "body": (172, 85), "light-ring": (80, 175), "lid": (168, 172)}
COLOURS = {"base": (0.93, 0.92, 0.89), "body": (0.93, 0.92, 0.89), "light ring": (0.99, 0.98, 0.94), "lid": (0.93, 0.92, 0.89)}
NAME = "co2-light-rev-0.7"


def together():
    a = cq.Assembly(name="CO2 light, case")
    for n, p in c.parts().items():
        a.add(p, name=n.replace(" ", "-"), color=cq.Color(*COLOURS[n]))
    return a


def step(assembly, path):
    assembly.export(path)
    same(path)


def in_case(board_file, path):
    """The board's own STEP file, colours and all, with the four parts round it."""
    doc = TDocStd_Document(TCollection_ExtendedString("MDTV-XCAF"))
    r = STEPCAFControl_Reader()
    r.SetColorMode(True)
    r.SetNameMode(True)
    r.ReadFile(board_file)
    r.Transfer(doc)
    shapes, colours, free = XCAFDoc_DocumentTool.ShapeTool_s(doc.Main()), XCAFDoc_DocumentTool.ColorTool_s(doc.Main()), TDF_LabelSequence()
    shapes.GetFreeShapes(free)
    whole = shapes.NewShape()
    TDataStd_Name.Set_s(whole, TCollection_ExtendedString("CO2 light"))
    for i in range(1, free.Length() + 1):
        shapes.AddComponent(whole, free.Value(i), cq.Location(c.board_at(cq.Compound.makeCompound(cq.importers.importStep(board_file).solids().vals()))).wrapped)
    for n, p in c.parts().items():
        q = shapes.AddShape(p.val().wrapped, False)
        TDataStd_Name.Set_s(q, TCollection_ExtendedString(n))
        colours.SetColor(q, cq.Color(*COLOURS[n]).wrapped, XCAFDoc_ColorType.XCAFDoc_ColorSurf)
        shapes.AddComponent(whole, q, TopLoc_Location())
    shapes.UpdateAssemblies()
    w = STEPCAFControl_Writer()
    w.SetColorMode(True)
    w.SetNameMode(True)
    w.Transfer(doc, STEPControl_StepModelType.STEPControl_AsIs)
    w.Write(path)
    same(path)


def same(path):
    s = open(path).read()  # the same shapes give the same file, whenever it is written
    a = s.index("FILE_NAME(")
    b = s.index(");", a)
    s = s[:a] + f"FILE_NAME('{os.path.basename(path)}','2027-01-01T00:00:00',(''),(''),'','','')" + s[b + 1 :]
    open(path, "w").write(s)


def stl(p):
    b = open(p, "rb").read()
    n = struct.unpack("<I", b[80:84])[0]
    index, V, F = {}, [], []
    for i in range(n):
        t = []
        for j in range(3):
            k = tuple(round(x, 4) for x in struct.unpack("<3f", b[84 + 50 * i + 12 + 12 * j : 84 + 50 * i + 24 + 12 * j]))
            if k not in index:
                index[k] = len(V)
                V.append(k)
            t.append(index[k])
        if len(set(t)) == 3:
            F.append(t)
    return V, F


def plate(folder, path):
    objects, items = [], []
    for i, (n, (x, y)) in enumerate(PLATE.items(), 1):
        V, F = stl(os.path.join(folder, n + ".stl"))
        cx, cy = ((min(v[k] for v in V) + max(v[k] for v in V)) / 2 for k in (0, 1))
        mesh = "".join('<vertex x="%g" y="%g" z="%g"/>' % v for v in V) + "</vertices><triangles>" + "".join('<triangle v1="%d" v2="%d" v3="%d"/>' % tuple(t) for t in F)
        objects.append(f'<object id="{i}" type="model" name="{n}"><mesh><vertices>{mesh}</triangles></mesh></object>')
        items.append(f'<item objectid="{i}" transform="1 0 0 0 1 0 0 0 1 {x - cx:g} {y - cy:g} 0"/>')
    head = '<?xml version="1.0" encoding="UTF-8"?>\n'
    model = f'{head}<model unit="millimeter" xml:lang="en-US" xmlns="http://schemas.microsoft.com/3dmanufacturing/core/2015/02"><metadata name="Title">CO2 light, the case\'s four parts</metadata><resources>{"".join(objects)}</resources><build>{"".join(items)}</build></model>'
    settings = next(p for p in (os.path.join(HERE, "print-settings.ini"), os.path.join(HERE, "..", "print-settings.ini")) if os.path.exists(p))
    ini = "".join("; " + line.strip() + "\n" for line in open(settings) if "=" in line and not line.startswith("#"))
    types = '<Types xmlns="http://schemas.openxmlformats.org/package/2006/content-types"><Default Extension="rels" ContentType="application/vnd.openxmlformats-package.relationships+xml"/><Default Extension="model" ContentType="application/vnd.ms-package.3dmanufacturing-3dmodel+xml"/><Default Extension="config" ContentType="text/plain"/></Types>'
    rels = '<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships"><Relationship Target="/3D/3dmodel.model" Id="rel-1" Type="http://schemas.microsoft.com/3dmanufacturing/2013/01/3dmodel"/></Relationships>'
    with zipfile.ZipFile(path, "w", zipfile.ZIP_DEFLATED) as z:
        for n, text in (("[Content_Types].xml", head + types), ("_rels/.rels", head + rels), ("3D/3dmodel.model", model), ("Metadata/Slic3r_PE.config", "; generated by PrusaSlicer 2.9.8\n" + ini)):
            z.writestr(zipfile.ZipInfo(n, (2027, 1, 1, 0, 0, 0)), text, zipfile.ZIP_DEFLATED)


def write(board_file, folder):
    os.makedirs(folder, exist_ok=True)
    for n, p in c.parts().items():
        cq.exporters.export(c.as_printed(n, p), os.path.join(folder, n.replace(" ", "-") + ".stl"), tolerance=0.01, angularTolerance=0.08)
    step(together(), os.path.join(folder, NAME + "-case.step"))
    in_case(board_file, os.path.join(folder, NAME + "-in-case.step"))
    plate(folder, os.path.join(folder, NAME + "-case.3mf"))
    for f in sorted(os.listdir(folder)):
        print(f"{os.path.getsize(os.path.join(folder, f)):9d}  {f}")


def meshes(folder):
    os.makedirs(folder, exist_ok=True)
    for n, p in c.parts().items():
        cq.exporters.export(p, os.path.join(folder, n.replace(" ", "_") + ".stl"), tolerance=0.004, angularTolerance=0.04)
    cq.exporters.export(c.scale(-0.02), os.path.join(folder, "ink.stl"), tolerance=0.004, angularTolerance=0.04)
