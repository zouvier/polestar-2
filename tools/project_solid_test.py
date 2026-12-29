"""Small offline controls. Run project_solid_check.py on the real files too."""
import tempfile
import unittest
from pathlib import Path

import numpy as np

from project_solid import build
from project_solid_archive import mesh_xml
from project_solid_check import vertices
from project_solid_mesh import compact, mm, stats, stl_bytes, stl_points, triangle_keys
from project_solid_shell import backed, boundary, contacts


class ProjectTests(unittest.TestCase):
    def setUp(self):
        self.xyz = np.array([[0., 0., 30.], [12., 0., 30.], [12., 9., 30.], [0., 9., 30.]])
        self.f = np.array([[0, 1, 2], [0, 2, 3]])

    def test_installed_frame(self):
        axes = mm(np.eye(3))
        np.testing.assert_array_equal(axes, [[1000, 0, 0], [0, 0, 1000], [0, -1000, 0]])
        self.assertGreater(np.linalg.det(axes), 0)
        np.testing.assert_allclose(mm(np.array([-0.035, .141, .964])), [-35, -964, 141])

    def test_weld_splits_only(self):
        raw = self.xyz[self.f].reshape(-1, 3)
        f = np.arange(6).reshape(-1, 3)
        x, t = compact(raw, f)
        self.assertEqual((len(x), len(boundary(x, t))), (4, 4))
        raw[3, 0] += .01
        self.assertEqual(len(compact(raw, f)[0]), 5)

    def test_inward_returns(self):
        x, f, info = backed(self.xyz, self.f, "paint")
        np.testing.assert_array_equal(x[f[:2]], self.xyz[self.f])
        self.assertEqual(info["boundary_edges"], 4)
        self.assertEqual(info["changed_triangles"], 0)
        self.assertAlmostEqual(x[:, 2].min(), 29.15, places=4)
        self.assertEqual(len(f), 12)
        geo = stats(x, f)
        self.assertEqual((geo["shells"], geo["genus"]), (1, 0))
        self.assertAlmostEqual(geo["volume_mm3"], 12*9*.85, places=3)

    def test_face_identity(self):
        original = triangle_keys(self.xyz, self.f)
        np.testing.assert_array_equal(original, triangle_keys(self.xyz, np.roll(self.f, 1, 1)))
        self.assertFalse(np.isin(triangle_keys(self.xyz, self.f[:, ::-1]), original).any())

    def test_bad_edges_and_intersections(self):
        with self.assertRaises(ValueError):
            boundary(self.xyz, np.vstack((self.f[0], self.f[1, ::-1])))
        with self.assertRaises(ValueError):
            boundary(self.xyz, np.vstack((self.f, self.f[0])))
        crossing = np.vstack((self.xyz, [[3., 1., 28.], [3., 1., 31.], [5., 1., 31.]]))
        self.assertEqual(len(contacts(crossing, np.array([[0, 1, 2], [4, 5, 6]]))), 2)

    def test_serialized_triangle_coordinates(self):
        x, f, _ = backed(self.xyz, self.f, "paint")
        x[0, 0] = np.float32(1e-9)
        data = stl_bytes(x, f)
        xml = bytearray()
        mesh_xml(xml.extend, x, f)
        v, t = vertices(bytes(xml))
        np.testing.assert_array_equal(stl_points(data), v[t])
        with self.assertRaises(ValueError):
            stl_points(data[:-1])

    def test_refuse_overwrite(self):
        with tempfile.TemporaryDirectory() as scratch:
            native, project = Path(scratch)/"native", Path(scratch)/"project"
            native.mkdir()
            project.mkdir()
            target = project / "parts" / "stl"
            target.mkdir(parents=True)
            with self.assertRaisesRegex(ValueError, "Existing"):
                build(native, project, project)
            with self.assertRaisesRegex(ValueError, "separate"):
                build(native, project, native)


if __name__ == "__main__":
    unittest.main()
