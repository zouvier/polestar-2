"""End-to-end regression fixtures for seams.py. No vehicle export is required."""

import csv
import hashlib
import json
import math
import struct
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

GAUGE = Path(__file__).with_name("seams.py").resolve()


def fixture(path, *, offset=0, gap=5, step=0.4, width=11.25, tilt=0, cap=None, fault=None):
    """Independent mirrored strips at X3900, in the P2 GLB frame.

    Move the entire joint, never a single edge. Even when the guide misses
    by 25 mm, both opposing strips have enough surface for all fit windows.
    """
    tree = {
        "asset": {"version": "2.0"},
        "extras": {"units": "metre", "axes": "source(X,Y,Z) to glTF(X,Z,-Y)"},
        "scene": 0,
        "scenes": [{"nodes": []}],
        "nodes": [],
        "meshes": [],
        "bufferViews": [],
        "accessors": [],
    }
    data = bytearray()
    pieces = {}

    def strip(name, hand, start, end, height, slope=0.0):
        # Unit across and outward axes are (0, 2h, -1) and (0, h, 2) / sqrt(5).
        vertices, indices = pieces.setdefault(name, ([], []))
        base = len(vertices) // 3
        for depth in (-4.0, 0.0):
            for x, u in ((3876, start), (3924, start), (3924, end), (3876, end)):
                w = height + slope * u + depth
                y = hand * (648 + (2 * (u + offset) + w) / math.sqrt(5))
                z = 1213 + (2 * w - u - offset) / math.sqrt(5)
                vertices.extend((x / 1000, z / 1000, -y / 1000))
        for face in (
            (0, 3, 2, 1),
            (4, 5, 6, 7),
            (0, 1, 5, 4),
            (1, 2, 6, 5),
            (2, 3, 7, 6),
            (3, 0, 4, 7),
        ):
            a, b, c, d = face if hand > 0 else face[::-1]
            indices.extend(base + i for i in (a, b, c, a, c, d))

    def block(values, positions):
        kind, width = ("f", 3) if positions else ("H", 1)
        data.extend(bytes(-len(data) % 4))
        raw = struct.pack(f"<{len(values)}{kind}", *values)
        tree["bufferViews"].append({"buffer": 0, "byteOffset": len(data), "byteLength": len(raw)})
        idx = len(tree["accessors"])
        meta = {
            "count": len(values) // width,
            "type": "VEC3" if positions else "SCALAR",
            "componentType": 5126 if positions else 5123,
            "bufferView": idx,
        }
        if positions:
            meta["min"] = [min(values[i::3]) for i in range(3)]
            meta["max"] = [max(values[i::3]) for i in range(3)]
        tree["accessors"].append(meta)
        data.extend(raw)
        return idx

    slope = math.tan(math.radians(tilt / 2))
    for hand, side in ((1, "r"), (-1, "l")):
        strip("panels-liftback", hand, -gap / 2 - width, -gap / 2, step / 2, slope)
        strip(
            "panels-rear-quarter-and-roof-rail-" + side,
            hand,
            gap / 2,
            gap / 2 + width,
            -step / 2,
            -slope,
        )
    if cap == "shoulder":
        strip("trim", -1, -gap / 2 - 8, -gap / 2 - 5, 1.2)
    if cap == "opening":
        strip("trim", -1, -0.5, 0.5, 1.2)
    for i, (name, (points, faces)) in enumerate(pieces.items()):
        tree["nodes"].append({"mesh": i, "extras": {"component_id": name}})
        tree["scenes"][0]["nodes"].append(i)
        primitive = {
            "attributes": {"POSITION": block(points, True)},
            "indices": block(faces, False),
        }
        tree["meshes"].append({"primitives": [primitive]})
    tree["buffers"] = [{"byteLength": len(data)}]
    if fault == "bounds":
        tree["accessors"][-2]["max"][0] = 0.0
    if fault == "transform":
        tree["nodes"][0]["scale"] = [1.0, 1.0, 1.0]
    if fault == "units":
        tree["extras"]["units"] = "mm"
    if fault == "missing":
        tree["nodes"][0]["extras"]["component_id"] = "other"
    if fault == "orphan":
        tree["scenes"][0]["nodes"].pop()
    if fault == "view":
        tree["bufferViews"][0]["byteOffset"] = len(data)
    header = json.dumps(tree, separators=(",", ":")).encode()
    header += b" " * (-len(header) % 4)
    path.write_bytes(
        struct.pack("<4s4I", b"glTF", 2, 28 + len(header) + len(data), len(header), 0x4E4F534A)
        + header
        + struct.pack("<II", len(data), 0x004E4942)
        + data
    )


class SeamTests(unittest.TestCase):
    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.glb = Path(folder.name) / "fixture.glb"
        self.ref = self.glb.with_suffix(".json")

    def invoke(self, *args, fail=None, fmt="json"):
        cmd = [
            sys.executable,
            str(GAUGE),
            str(self.glb),
            "--group",
            "hatch-quarter",
            "--format",
            fmt,
            *args,
        ]
        p = subprocess.run(cmd, capture_output=True, text=True, check=False)
        if fail:
            self.assertNotEqual(p.returncode, 0)
            self.assertIn(fail, p.stderr)
            self.assertEqual(p.stdout, "")
            return None
        self.assertEqual(p.returncode, 0, p.stderr)
        return json.loads(p.stdout) if fmt == "json" else p.stdout

    def cut(self, *args, **opts):
        fixture(self.glb, **opts)
        data = self.invoke(*args)
        self.assertEqual(data["model_sha256"], hashlib.sha256(self.glb.read_bytes()).hexdigest())
        self.assertEqual(data["script_sha256"], hashlib.sha256(GAUGE.read_bytes()).hexdigest())
        for r in data["rows"]:
            if r["station"] != 3900:
                self.assertEqual(r["status"], "excluded")
        return {r["side"]: r for r in data["rows"] if r["station"] == 3900}

    def test_moved_narrow_joint_and_signed_deltas(self):
        self.cut(offset=-25)
        self.ref.write_text(json.dumps(self.invoke()))
        for side, row in self.cut("--compare", self.ref, offset=25, gap=5.5, step=-0.6).items():
            self.assertEqual(row["status"], "measured")
            self.assertEqual(row["previous_status"], "measured")
            expected = {
                "gap": 5.5,
                "step": -0.6,
                "delta_gap": 0.5,
                "delta_step": -1.0,
                "center_movement": 50.0,
                "seed_distance": 25.0,
                "delta_center_z": -50 / math.sqrt(5),
                "delta_center_y": (100 if side == "R" else -100) / math.sqrt(5),
            }
            for key, value in expected.items():
                self.assertAlmostEqual(row[key], value, delta=0.001, msg=key)
        csv_rows = list(csv.DictReader(self.invoke("--compare", self.ref, fmt="csv").splitlines()))
        self.assertEqual(sum(bool(r["delta_step"]) for r in csv_rows), 2)

    def test_occlusion_has_no_delta(self):
        self.cut(offset=-25)
        self.ref.write_text(json.dumps(self.invoke()))
        for target, why in (
            ("shoulder", "shoulder blocked by trim"),
            ("opening", "opening covered by trim"),
        ):
            rows = self.cut("--compare", self.ref, offset=-25, cap=target)
            self.assertEqual(rows["L"]["status"], "excluded")
            self.assertEqual(rows["L"]["reason"], why)
            self.assertNotIn("delta_step", rows["L"])
            self.assertNotIn("gap", rows["L"])
            self.assertEqual(rows["R"]["status"], "measured")

    def test_no_fallback_for_short_missing_or_reversed_skins(self):
        for opts in ({"width": 8.5}, {"offset": 49}, {"offset": -49}, {"gap": -1}):
            for row in self.cut(**opts).values():
                self.assertEqual(row["status"], "excluded", opts)
                self.assertNotIn("step", row)

    def test_large_step_is_retained_and_steep_tilt_is_diagnostic(self):
        for row in self.cut(step=-2.5).values():
            self.assertEqual(row["status"], "measured")
            self.assertAlmostEqual(row["step"], -2.5, delta=0.001)
        self.ref.write_text(json.dumps(self.invoke()))
        for row in self.cut("--compare", self.ref, tilt=24).values():
            self.assertEqual(row["status"], "diagnostic")
            self.assertAlmostEqual(row["tilt"], 24, delta=0.001)
            self.assertNotIn("delta_step", row)
            self.assertIn("diagnostic_delta_step", row)

    def test_incompatible_references_and_bad_pitch(self):
        self.cut()
        data = self.invoke()
        dense = self.invoke("--pitch", "5")
        self.assertGreater(len(dense["rows"]), len(data["rows"]))
        self.assertTrue(all(r in dense["rows"] for r in data["rows"]))
        self.ref.write_text(json.dumps(dense))
        self.invoke("--compare", self.ref, fail="same unique stations")
        data["rows"].append(data["rows"][0])
        self.ref.write_text(json.dumps(data))
        self.invoke("--compare", self.ref, fail="same unique stations")
        data["script_sha256"] = "0" * 64
        self.ref.write_text(json.dumps(data))
        self.invoke("--compare", self.ref, fail="exact script")
        self.invoke("--pitch", "0", fail="positive integer")

    def test_invalid_geometry(self):
        for fault, why in (
            ("bounds", "bounds disagree"),
            ("units", "declared axes"),
            ("transform", "transforms"),
            ("missing", "missing component IDs"),
            ("orphan", "unreachable"),
            ("view", "out of bounds"),
        ):
            fixture(self.glb, cap="shoulder", fault=fault)
            self.invoke(fail=why)
        self.glb.write_bytes(self.glb.read_bytes()[:-1])
        self.invoke(fail="complete GLB")


if __name__ == "__main__":
    unittest.main(verbosity=2)
