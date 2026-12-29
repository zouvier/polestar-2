"""Small geometry and bad-input probes. Pass the project build directory."""
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest
from unittest.mock import Mock
import zlib

import numpy as np

TOOLS = Path(__file__).resolve().parents[1] / "tools"
sys.path[:0] = [str(TOOLS), str(TOOLS / "faceted/tests")]

from test_companion import encode, tetra  # noqa: E402
from project_solid_mesh import HEADER  # noqa: E402
from project_step import check_position, install, style_skin, verify_skin  # noqa: E402
from project_step_check import readback  # noqa: E402
from assemblies import confirm, inspect, write_step  # noqa: E402

BUILD = Path(sys.argv.pop(1)).resolve() if __name__ == "__main__" else Path("build")


class ProjectStep(unittest.TestCase):
    def test_placement_units_and_ownership(self):
        scene = Mock()
        scene.parts = {"a": dict(assembly_id="hood", translation=[0.029, -0.074, 0.033], geometry="native")}
        scene.source.return_value = "translated"
        native = dict(assembly_id="hood", component="Bracket", fit_verified=False,
                      geometry={"min_mm": [0, 0, 0], "max_mm": [2, 3, 4]})
        delta = [29, -33, -74]
        row = dict(native, individual_stl=True, solid_source="translated",
                   solid_detail={"translation_mm": delta}, geometry={"min_mm": delta, "max_mm": [31, -30, -70]})
        reference = {"a": dict(solid_source="translated", delta_mm=delta)}
        self.assertEqual(check_position("a", native, row, scene, reference), delta)
        for change in (dict(solid_source="alias"), dict(solid_source="fitted"), dict(individual_stl=False),
                       dict(solid_detail={"translation_mm": [58, -66, -148]}), dict(geometry=native["geometry"])):
            with self.subTest(change=change), self.assertRaises(ValueError):
                check_position("a", native, {**row, **change}, scene, reference)

    def test_outer_triangle_winding(self):
        scene = Mock()
        scene.items.return_value = [{"triangles": 1}]
        scene.read.return_value = (np.asarray(tetra()[0]), np.array([[0, 1, 2]]))
        for index, reverse in enumerate((False, True)):
            faces = tetra()
            if reverse:
                faces[0].reverse()
            data = HEADER.ljust(80, b"\0") + encode(faces)[80:]
            row = dict(stl_crc32=zlib.crc32(data), geometry=dict(triangles=4, shells=1))
            if index == 0:
                verify_skin(scene, row, data)
            else:
                with self.assertRaisesRegex(ValueError, "reversed"):
                    verify_skin(scene, row, data)

    def test_reopen_installed_and_reject_tampering(self):
        with tempfile.TemporaryDirectory(prefix="P2 installed ") as name:
            root = Path(name)
            stl, single, raw, placed = [root / n for n in ("sample.stl", "one.step", "raw.step", "placed.step")]
            stl.write_bytes(encode(tetra(10)))
            subprocess.run([BUILD / "tools/faceted/p2_faceted_step", stl, single, "Test"], check=True)
            paint = [0.19, 0.27, 0.35]
            style_skin(single, paint)
            item = dict(id="test-part", product="Test", step=str(single), stl=str(stl), representation="faceted",
                        translation_mm=[29, -33, -74], bounds_mm=[10, -12, 100, 12, -9, 104],
                        base_color_linear=paint, project_triangles=1, stl_sha256="test")
            plan = dict(name="test", units="mm", fit_verified=False, parts=[item])
            write_step(plan, raw, BUILD / "p2_collect")
            stats = inspect(plan, raw, BUILD / "p2_kit_check")
            confirm(plan, stats)
            title = "P2 | test"
            install(raw, placed, plan, title)
            result = readback(placed, title, [item], stats)
            self.assertEqual(result["min_mm"], [39, -45, 26])
            self.assertEqual(result["max_mm"], [41, -42, 30])
            original = placed.read_bytes()
            for marker, replacement in [
                (b"2.9000000000000000E+01", b"5.8000000000000000E+01"),
                (b"'test-part','',#5", b"'wrong-part','',#5"),
                (b"PRODUCT('Test','Test'", b"PRODUCT('Other','Other'"),
            ]:
                with self.subTest(marker=marker):
                    bad = original.replace(marker, replacement, 1)
                    self.assertNotEqual(original, bad)
                    placed.write_bytes(bad)
                    with self.assertRaises(ValueError):
                        readback(placed, title, [item], stats)


if __name__ == "__main__":
    unittest.main()
