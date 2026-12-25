"""Controlled AP214 parent and occurrence failures, including imported placement."""

import json
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools/faceted/tests"))
from test_companion import encode, tetra  # noqa: E402

WRITER, JOIN, CHECKER = sys.argv[1:]
del sys.argv[1:]


class Assembly(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory(prefix="P2 STEP test ")
        self.addCleanup(tmp.cleanup)
        self.base = Path(tmp.name)
        self.out = self.base / "pair.step"
        self.plan = {"name": "pair", "units": "mm", "fit_verified": False, "parts": []}
        for n, name in enumerate(["front-a", "front-b"]):
            stl, step = self.base / (name + ".stl"), self.base / (name + ".step")
            stl.write_bytes(encode(tetra(30.0 + n * 100)))
            subprocess.run([WRITER, stl, step, name], check=True, capture_output=True)
            self.plan["parts"].append(
                dict(id=name, product=name, stl=str(stl), step=str(step), representation="faceted")
            )

    def execute(self, program, ok=True):
        result = subprocess.run(program, input=json.dumps(self.plan).encode(), capture_output=True)
        self.assertEqual(result.returncode == 0, ok, result.stderr)
        return result.stdout

    def test_preserves_identity_strings_and_coordinates(self):
        step = Path(self.plan["parts"][1]["step"])
        source = step.read_text()
        change = source.replace("FACETED_BREP from installed STL in mm", "OEM''s view #555; #12")
        self.assertNotEqual(source, change)
        step.write_text(change)
        issued = self.execute([JOIN])
        self.assertIn(b"OEM''s view #555; #12", issued)
        self.assertEqual(issued, self.execute([JOIN]))
        self.out.write_bytes(issued)
        stats = json.loads(self.execute([CHECKER, self.out]).split(b"RESULT ")[-1])
        self.assertEqual(set(stats), {"front-a", "front-b"})
        self.assertTrue(all(row["faces"] == 4 and row["vertex_delta_mm"] == 0.0 for row in stats.values()))
        # A shifted occurrence, swapped ID or shifted input must not pass.
        for old, new in [
            (
                b"#21=AXIS2_PLACEMENT_3D('',#12,",
                b"#900001=CARTESIAN_POINT('',(20.,0.,0.));\n#21=AXIS2_PLACEMENT_3D('',#900001,",
            ),
            (b"'front-a','',#5,", b"'front-c','',#5,"),
            (b"PRODUCT('front-a','front-a'", b"PRODUCT('other','other'"),
        ]:
            with self.subTest(change=new):
                modified = issued.replace(old, new, 1)
                self.assertNotEqual(modified, issued)
                self.out.write_bytes(modified)
                self.execute([CHECKER, self.out], False)
        self.out.write_bytes(issued)
        Path(self.plan["parts"][0]["stl"]).write_bytes(encode(tetra(31.0)))
        self.execute([CHECKER, self.out], False)

    def test_rejects_bad_records(self):
        step = Path(self.plan["parts"][1]["step"])
        source = step.read_text()
        for old, new in [
            ("#18=CLOSED_SHELL(", "#17=CLOSED_SHELL("),
            ("FACETED_BREP('front-b',#18)", "FACETED_BREP('front-b',#99999999)"),
            ("SI_UNIT(.MILLI.,.METRE.)", "SI_UNIT($,.METRE.)"),
            ("#17=FACETED_BREP(", "#17=UNKNOWN("),
            ("ENDSEC;\nEND-ISO", "END-ISO"),
        ]:
            with self.subTest(change=new):
                edited = source.replace(old, new, 1)
                self.assertNotEqual(source, edited)
                step.write_text(edited)
                self.execute([JOIN], False)

    def test_rejects_invalid_plan(self):
        for field, value in [
            ("id", "front-a"),
            ("product", "front-a"),
            ("id", "unsafe'"),
            ("representation", "native"),
        ]:
            with self.subTest(field=field, value=value):
                row = self.plan["parts"][1]
                original = row[field]
                row[field] = value
                self.execute([JOIN], False)
                row[field] = original
        self.plan["units"] = "in"
        self.execute([JOIN], False)
        self.plan["units"] = "mm"
        self.plan["fit_verified"] = True
        self.execute([JOIN], False)


if __name__ == "__main__":
    unittest.main()
