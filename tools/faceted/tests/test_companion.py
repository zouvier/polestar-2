"""CLI tests. Supply the directory containing the two executables."""
import csv
import os
from pathlib import Path
import struct
import subprocess
import sys
import tempfile
import unittest

BASE = Path(__file__).resolve().parents[1]
EXE = ".exe" if os.name == "nt" else ""
if __name__ == "__main__":
    if len(sys.argv)<2:
        sys.exit("usage: python tests/test_companion.py DIRECTORY_WITH_EXECUTABLES")
    BIN = Path(sys.argv.pop(1)).resolve()
else:
    BIN = Path(os.environ.get("P2_COMPANION_BIN", BASE / "build")).resolve()
WRITER = BIN / ("p2_faceted_step"+EXE)
READER = BIN / ("p2_check_step"+EXE)
BATCH = BASE / "batch.py"
BBOX = ["min_x_mm","min_y_mm","min_z_mm","max_x_mm","max_y_mm","max_z_mm"]


def tetra(x=2048.125):
    points = [(x,-12.,100.), (x+2,-12.,100.), (x,-9.,100.), (x,-12.,104.)]
    return [[points[i] for i in order] for order in
            ((0,2,1),(0,1,3),(1,2,3),(2,0,3))]


def encode(faces):
    # Ignore stored normals: the ordered vertices are authoritative.
    return (struct.pack("<80sI",b"solid binary tetra",len(faces))
            + b"".join(struct.pack("<12fH",0,0,0,*a,*b,*c,0) for a,b,c in faces))


@unittest.skipUnless(__name__=="__main__" or WRITER.is_file(),"build the CLI first")
class Cli(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory(prefix="P2 unit ")
        self.addCleanup(tmp.cleanup)
        self.here = Path(tmp.name)
        self.src = self.here / "example.stl"
        self.out = self.here / "output.step"
        self.src.write_bytes(encode(tetra()))

    def command(self, *args, success=True):
        res = subprocess.run(args, cwd=self.here, text=True, capture_output=True,
                             env=dict(os.environ,SOURCE_DATE_EPOCH="1798156800"))
        self.assertEqual(res.returncode==0,success,(args,res.stdout,res.stderr))
        return res.stdout

    def test_deterministic_preserved_product(self):
        out=self.command(WRITER,self.src,self.out)
        self.assertEqual(float(out.split()[5]),4)
        data=self.out.read_bytes()
        self.assertIn(b"PRODUCT('example','example'",data)
        self.assertIn(b"SI_UNIT(.MILLI.,.METRE.)",data)
        self.assertIn(b"2026-12-25T00:00:00Z",data)
        for kind,n in ((b"CARTESIAN_POINT",4),(b"FACE_SURFACE",4),(b"POLY_LOOP",4),
                       (b"FACE_OUTER_BOUND",4),(b"PLANE",4),(b"FACETED_BREP",1)):
            self.assertEqual(data.count(b"="+kind+b"("),n)
        second=self.here/"copy.stp"
        self.command(WRITER,self.src,second,"example")
        self.assertEqual(second.read_bytes(),data)

    def test_reject_invalid_source(self):
        bad=tetra()
        bad[0][0]=(2048.125244140625,-12.,100.) # one float ULP, never weld
        deg=tetra()
        deg[0][0]=deg[0][1]
        flipped=tetra()
        flipped[1].reverse()
        missing=tetra()[:-1]+[[tetra()[0][0],tetra()[0][2],(2500.,-20.,101.)]]
        nan=tetra()
        nan[0][0]=(float("nan"),0.,0.)
        for name,blob in {
            "near":encode(bad), "degenerate":encode(deg), "open":encode(missing),
            "duplicate":encode(tetra()+tetra()[:1]), "flip":encode(flipped),
            "inward":encode([t[::-1] for t in tetra()]), "nan":encode(nan),
            "two shells":encode(tetra()+tetra(4000.)), "ascii":b"solid part\nendsolid",
            "truncated":encode(tetra())[:-1], "trailing bytes":encode(tetra())+b"xxx",
        }.items():
            with self.subTest(name):
                self.src.write_bytes(blob)
                self.command(WRITER,self.src,self.out,success=False)
                self.assertFalse(self.out.exists())

    def test_identity_and_no_clobber(self):
        for key in ("", "a'b", "../escape", "a\nb", "x"*129):
            self.command(WRITER,self.src,self.out,key,success=False)
        self.assertFalse(self.out.exists())
        self.out.write_bytes(b"native")
        self.command(WRITER,self.src,self.out,success=False)
        self.assertEqual(self.out.read_bytes(),b"native")
        self.command(WRITER,self.src,self.src,success=False)
        self.assertEqual(self.src.read_bytes(),encode(tetra()))

    def model(self, items):
        root=self.here/"model"
        path=root/"parts"/"stl"/"a"
        path.mkdir(parents=True,exist_ok=True)
        with (root/"parts"/"parts.csv").open("w",newline="") as f:
            writer=csv.writer(f)
            writer.writerow(["component_id","stl","step_file","triangles","shells",
                             "volume_mm3","class",*BBOX])
            for key,step in items:
                rel="parts/stl/a/"+key+".stl"
                writer.writerow([key,rel,step,4,1,4.000001,'Unicode • "a", b',
                                 2048.125,-12,100,2050.125,-9,104])
                if not step:
                    (root/rel).write_bytes(self.src.read_bytes())
        return root

    def batch(self,root,dst,*options,success=True):
        return self.command(sys.executable,BATCH,root,dst,"--writer",WRITER,*options,success=success)

    def test_select_only_empty_and_quarantine_failures(self):
        root=self.model([("test",""),("omit","cad/native.step"),("bad","")])
        native=root/"cad"/"native.step"
        native.parent.mkdir()
        native.write_bytes(b"must remain unchanged")
        csvfile=root/"parts/parts.csv"
        initial=csvfile.read_bytes()
        (root/"parts/stl/a/bad.stl").write_bytes(encode([t[::-1] for t in tetra()]))
        dst=self.here/"new"
        self.batch(root,dst,"--write-only",success=False)
        self.assertEqual([p.name for p in dst.glob("*.step")],["test.step"])
        with (dst/"manifest.csv").open() as f:
            rows=list(csv.DictReader(f))
        self.assertEqual([r["status"] for r in rows],["unverified","failed"])
        self.assertEqual(native.read_bytes(),b"must remain unchanged")
        self.assertEqual(initial,csvfile.read_bytes())
        self.batch(root,dst,"--write-only",success=False)
        self.batch(root,root/"new","--write-only",success=False)
        self.assertFalse((root/"new").exists())

    def test_reject_ambiguous_input(self):
        for items in [[("abc",""),("abc","native")],[("ABC",""),("abc","")],[("a"," ")]]:
            root=self.model(items)
            self.batch(root,self.here/"new","--write-only",success=False)
        root=self.model([("ok","")])
        path=root/"parts"/"parts.csv"
        path.write_text(path.read_text().replace("parts/stl/a/ok.stl","../../ok.stl"))
        self.batch(root,self.here/"new","--write-only",success=False)
        self.assertFalse((self.here/"new").exists())

    def test_checker_failure_does_not_publish(self):
        root=self.model([("test","")])
        dst=self.here/"quarantine"
        self.batch(root,dst,"--checker",WRITER,success=False)
        self.assertFalse(list(dst.glob("*.step")))
        self.assertIn("failed",(dst/"manifest.csv").read_text())

    @unittest.skipUnless(READER.exists(),"no OCCT checker in writer-only build")
    def test_readback_and_mismatched_geometry(self):
        root=self.model([("checked",""),("skip","cad/envelope.step")])
        dst=self.here/"checked"
        self.batch(root,dst,"--checker",READER)
        with (dst/"manifest.csv").open() as f:
            row,=csv.DictReader(f)
        self.assertEqual(row["status"],"verified")
        self.assertAlmostEqual(float(row["step_volume_mm3"]),4,places=9)
        self.assertEqual([float(row[k]) for k in BBOX],[2048.125,-12,100,2050.125,-9,104])
        self.src.write_bytes(encode(tetra(2048.125244140625)))
        self.command(READER,self.src,dst/"checked.step",success=False)
        self.src.write_bytes(encode(tetra()))
        self.out.write_bytes((dst/"checked.step").read_bytes().replace(b".MILLI.",b".CENTI."))
        self.command(READER,self.src,self.out,success=False)
        self.out.write_text("not a STEP")
        self.command(READER,self.src,self.out,success=False)


if __name__=="__main__":
    unittest.main(verbosity=2)
