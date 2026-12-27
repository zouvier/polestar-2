"""Analytic and end-to-end tests. No vehicle or external resources."""
import json
import math
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

import numpy as np

import seams
import seam_sections as sec
from seams_test import fixture


def lines(q):
    return np.array(q, dtype=float).reshape(-1, 2, 2)


def part(q):
    uv = lines(q)
    return sec.Section("test", uv, np.arange(len(uv)), np.zeros((len(uv), 3)))


def rect(x, y, w, h):
    p = [(x, y), (x + w, y), (x + w, y + h), (x, y + h)]
    return list(zip(p, p[1:] + p[:1]))


class SectionTests(unittest.TestCase):
    def test_segments(self):
        for a, b, expected in [
            ([0, 0, 3, 0], [1, -2, 1, 2], 0),
            ([0, 0, 3, 0], [1, 0, 4, 0], 0),
            ([0, 0, 3, 0], [3, 0, 4, 0], 0),
            ([0, 0, 3, 0], [4, 2, 5, 3], math.sqrt(5)),
            ([-2, -3, 2, -3], [0, 2, 0, 1], 4),
            ([-10, -20, 0, -20], [-8, -18, -7, -18], 2),
        ]:
            for p, q in [(a, b), (b, a)]:
                _, _, x, y = sec.closest(lines(p), lines(q))
                self.assertAlmostEqual(np.linalg.norm(x - y), expected)
        with self.assertRaises(seams.Reject):
            sec.closest(lines([]), lines(a))

    def test_other_loop(self):
        a = part(rect(-5, -1, 3, 2) + rect(20, -1, 1, 2))
        b = part(rect(2, -2, 3, 4) + rect(21.5, -1, 1, 2))
        _, _, x, y = sec.closest(a.uv, b.uv)
        self.assertAlmostEqual(np.linalg.norm(x - y), 0.5)
        _, _, x, y = sec.closest(sec.local_contour(a).uv, sec.local_contour(b).uv)
        self.assertAlmostEqual(np.linalg.norm(x - y), 4)

    def test_contour_rejections(self):
        for q in [rect(0, 1, 1, 1)[:-1], rect(1, 0, 1, 1) + rect(-2, 0, 1, 1)]:
            with self.assertRaises(seams.Reject):
                sec.local_contour(part(q))

    def test_nested_projection(self):
        # The two returns overlap along U, with 2 mm of actual separation.
        f = sec.Frame(np.zeros(3), *np.eye(3))
        a = part(rect(-5, 0, 6, 1))
        b = part(rect(-2, -3, 7, 1))
        r = sec.inspect(f, a, b)
        self.assertAlmostEqual(r["minimum"]["distance"], 2)
        self.assertAlmostEqual(r["profile_support"]["du"], -3)

    def test_rotated_plane_and_rejection(self):
        t = seams.unit(np.array([1., 3., 2.]))
        r, n = seams.frame(t, np.array([1., 0., 0.]), np.array([0., 1., 0.]))
        f = sec.Frame(np.array([13., 11., -3.]), t, r, n)
        xyz = [f.center + w * t + u * r + v * n for w, u, v in
               [(-3, -1, 0), (3, -1, 0), (3, 3, 2)]]
        m = seams.Mesh(np.array(xyz), np.array([[0, 1, 2]]))
        cut = sec.section(m, "triangle", f)
        np.testing.assert_allclose(cut.uv[0], [[-1, 0], [1, 1]], atol=1e-9)
        f.center = xyz[0]
        with self.assertRaises(seams.Reject):
            sec.section(m, "triangle", f)

    def test_cli_keeps_veto_and_measured_rows(self):
        with tempfile.TemporaryDirectory() as dest:
            path = Path(dest) / "example.glb"
            fixture(path, gap=5, step=0.4, cap="shoulder")
            data = json.loads(subprocess.check_output([
                sys.executable, str(Path(sec.__file__)), str(path),
                "--group", "hatch-quarter", "--controls",
            ]))
            fixture_rows = [x for x in data["rows"] if x["gauge"]["station"] == 3900]
            self.assertEqual(len(fixture_rows), 2)
            by_hand = {r["gauge"]["side"]: r for r in fixture_rows}
            self.assertEqual(by_hand["R"]["gauge"]["status"], "measured")
            self.assertEqual(by_hand["L"]["gauge"]["status"], "excluded")
            self.assertIn("trim", by_hand["L"]["gauge"]["reason"])
            self.assertNotIn("gap", by_hand["L"]["gauge"])
            for r in fixture_rows:
                self.assertAlmostEqual(r["nearest_loops"]["minimum"]["distance"], 5, places=3)
            self.assertTrue(any("unknown" in x for x in data["rows"]))


if __name__ == "__main__":
    unittest.main()
