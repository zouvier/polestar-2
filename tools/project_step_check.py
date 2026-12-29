"""Reopen the finished installed AP214 bytes with XDE, separately from collection."""
import math

from OCP.Bnd import Bnd_Box
from OCP.BRepBndLib import BRepBndLib
from OCP.BRepCheck import BRepCheck_Analyzer
from OCP.BRepGProp import BRepGProp
from OCP.GProp import GProp_GProps
from OCP.IFSelect import IFSelect_RetDone
from OCP.OSD import OSD_ThreadPool
from OCP.Quantity import Quantity_Color
from OCP.STEPCAFControl import STEPCAFControl_Reader
from OCP.TCollection import TCollection_ExtendedString
from OCP.TDF import TDF_Label, TDF_LabelSequence
from OCP.TDataStd import TDataStd_Name
from OCP.TDocStd import TDocStd_Document
from OCP.TopAbs import TopAbs_FACE, TopAbs_SOLID, TopAbs_VERTEX
from OCP.TopExp import TopExp
from OCP.TopTools import TopTools_IndexedMapOfShape
from OCP.XCAFDoc import XCAFDoc_ColorSurf, XCAFDoc_ColorTool, XCAFDoc_DocumentTool

from assemblies import require


def label(item):
    name = TDataStd_Name()
    require(item.FindAttribute(TDataStd_Name.GetID_s(), name), "No product name")
    return name.Get().ToExtString()


def count(shape, kind):
    items = TopTools_IndexedMapOfShape()
    TopExp.MapShapes_s(shape, kind, items)
    return items.Extent()


def bounds(shape):
    box = Bnd_Box()
    BRepBndLib.AddOptimal_s(shape, box, False, False)
    return box.Get()


def compare(shape, transform, part, original):
    ident = part["id"]
    delta = part["translation_mm"]
    for i in range(3):
        for j in range(4):
            expected = delta[i] if j == 3 else float(i == j)
            require(abs(transform.Value(i + 1, j + 1) - expected) < 1e-10, "Misplaced occurrence " + ident)
    require(BRepCheck_Analyzer(shape, True, False).IsValid() and count(shape, TopAbs_SOLID) == 1
            and count(shape, TopAbs_FACE) == original["faces"] and count(shape, TopAbs_VERTEX) == original["vertices"],
            "Invalid solid or changed topology " + ident)
    limits = bounds(shape)
    error = max(abs(v - base - shift) for v, base, shift in zip(limits, part["bounds_mm"], delta * 2))
    require(error <= 1e-5, "Unexpected installed bounds " + ident)
    props = GProp_GProps()
    if part["representation"] == "native":
        BRepGProp.VolumeProperties_s(shape, props, 1e-6, True)
    else:
        BRepGProp.VolumeProperties_s(shape, props, True, False, False)
    volume = props.Mass()
    require(volume > 0 and math.isclose(volume, original["volume_mm3"], rel_tol=1e-8, abs_tol=1e-5),
            "Unexpected installed volume " + ident)
    return dict(product=part["product"], representation=part["representation"], translation_mm=delta,
                bounds_mm=limits, bound_delta_mm=error, faces=original["faces"], vertices=original["vertices"],
                volume_mm3=volume, volume_delta_mm3=abs(volume - original["volume_mm3"]),
                source_vertex_delta_mm=original["vertex_delta_mm"])


def readback(path, title, parts, originals):
    OSD_ThreadPool.DefaultPool_s(1).SetNbDefaultThreadsToLaunch(1)
    doc = TDocStd_Document(TCollection_ExtendedString("MDTV-XCAF"))
    reader = STEPCAFControl_Reader()
    reader.SetNameMode(True)
    reader.SetColorMode(True)
    require(reader.ReadFile(str(path)) == IFSelect_RetDone and reader.Transfer(doc), "STEP read failed")
    tool = XCAFDoc_DocumentTool.ShapeTool_s(doc.Main())
    roots, children = TDF_LabelSequence(), TDF_LabelSequence()
    tool.GetFreeShapes(roots)
    require(roots.Length() == 1 and label(roots.Value(1)) == title
            and tool.GetComponents_s(roots.Value(1), children, False) and children.Length() == len(parts),
            "Unexpected assembly or product count")
    records = {}
    for i, part in enumerate(parts, 1):
        occ, ref = children.Value(i), TDF_Label()
        ident = part["id"]
        require(label(occ) == ident and ident not in records and tool.GetReferredShape_s(occ, ref)
                and not tool.IsAssembly_s(ref) and label(ref) == part["product"], "Wrong occurrence " + ident)
        transform = tool.GetLocation_s(occ).Transformation()
        row = compare(tool.GetShape_s(occ), transform, part, originals[ident])
        if part["representation"] == "faceted":
            colour = Quantity_Color()
            require(XCAFDoc_ColorTool.GetColor_s(ref, XCAFDoc_ColorSurf, colour), "Missing hood colour")
            rgb = [colour.Red(), colour.Green(), colour.Blue()]
            require(max(abs(a - b) for a, b in zip(rgb, part["base_color_linear"])) <= 1e-5,
                    "Changed hood colour")
            row.update(base_color_linear=rgb, project_triangles=part["project_triangles"],
                       stl_sha256=part["stl_sha256"])
        records[ident] = row
    limits = list(zip(*(r["bounds_mm"] for r in records.values())))
    lo, hi = [min(v) for v in limits[:3]], [max(v) for v in limits[3:]]
    return dict(min_mm=lo, max_mm=hi, spans_mm=[a - b for a, b in zip(hi, lo)], solids=len(parts),
                products=records)
