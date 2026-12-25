"""Trace matching STEP instance and GLB section lines in the vehicle frame."""

import numpy as np
from OCP.IntCurvesFace import IntCurvesFace_ShapeIntersector
from OCP.gp import gp_Pnt, gp_Dir, gp_Lin
from OCP.STEPCAFControl import STEPCAFControl_Reader
from OCP.TDocStd import TDocStd_Document
from OCP.TCollection import TCollection_ExtendedString
from OCP.XCAFDoc import XCAFDoc_DocumentTool
from OCP.IFSelect import IFSelect_RetDone
from OCP.TDF import TDF_LabelSequence, TDF_Label
from OCP.TDataStd import TDataStd_Name

if not __debug__:
    raise RuntimeError("This inspection requires Python assertions. Omit -O.")


def label(n):
    a = TDataStd_Name()
    assert n.FindAttribute(TDataStd_Name.GetID_s(), a)
    return a.Get().ToExtString()


def shapes(file):
    doc = TDocStd_Document(TCollection_ExtendedString("MDTV-XCAF"))
    r = STEPCAFControl_Reader()
    r.SetNameMode(True)
    assert r.ReadFile(file) == IFSelect_RetDone and r.Transfer(doc)
    tool = XCAFDoc_DocumentTool.ShapeTool_s(doc.Main())
    roots = TDF_LabelSequence()
    tool.GetFreeShapes(roots)
    assert roots.Length() == 1
    items = TDF_LabelSequence()
    assert tool.GetComponents_s(roots.Value(1), items)
    for i in range(1, items.Length() + 1):
        occ = items.Value(i)
        ref = TDF_Label()
        assert tool.GetReferredShape_s(occ, ref)
        assert label(occ) == label(ref)
        yield label(ref), tool.GetShape_s(occ)


class PairedSections:
    def __init__(self, d, step):
        self.d = d
        self.step = step
        self.probes = {}
        self.lines = []

    def line(self, n, a, b):
        direction = b - a
        if n not in self.probes:
            obj = IntCurvesFace_ShapeIntersector()
            obj.Load(self.step[n], 1.0e-6)
            self.probes[n] = obj
        obj = self.probes[n]
        obj.Perform(gp_Lin(gp_Pnt(*a), gp_Dir(*direction)), 0.0, float(np.linalg.norm(direction)))
        assert obj.IsDone()

        def clean(values):
            r = np.array(sorted(values))
            return r[np.r_[True, np.diff(r) > 1.0e-5]] if len(r) else r

        v = clean([obj.WParameter(i) for i in range(1, obj.NbPnt() + 1)])
        w = clean([np.linalg.norm(np.array(h.position) - a) for h in self.d[n].ray_cast(a, b)])
        assert len(v) == len(w), (n, a, b, v, w)
        err = max(abs(v - w), default=0.0)
        assert err < 0.16, (n, a, b, v, w, err)
        self.lines.append((n, err))
        return np.array([v, w])

    def axial(self, n, origin, axis, lower, upper, offset):
        return lower + self.line(n, origin + axis * lower + offset, origin + axis * upper + offset)
