"""Run python tools/project_set_test.py from the checkout. No downloads or builds."""
from contextlib import redirect_stdout
from io import StringIO
import json
import os
from pathlib import Path
import runpy
from tempfile import TemporaryDirectory
from unittest import TestCase, main
from unittest.mock import patch
from zipfile import ZipFile

from package import SEAL, archive, digest, manifest, release, tree
from project_set import dependencies, listing, pairs, separate
from project_set_check import RECEIPT, stage_names, steps, viewer_files, CAD, MODULES


DOWNLOADS = runpy.run_path(str(Path(__file__).with_name("release-assets.py")))


class ProjectTests(TestCase):
    def setUp(self):
        work = TemporaryDirectory()
        self.addCleanup(work.cleanup)
        self.root = Path(work.name)

    def test_closed_output_lists(self):
        self.assertEqual([len(stage_names(k, True)) for k in ("shape", "profiles", "draw", "step", "references")],
                         [8, 55, 65, 6, 44])
        self.assertEqual(stage_names("step", False), set())
        profiles = stage_names("profiles", False)
        self.assertEqual(len(profiles), 49)
        self.assertFalse(any(k.endswith(".step") for k in profiles))
        self.assertIn("gauges/door-creases.pdf", profiles)
        self.assertNotIn("sections/envelope/X875.dxf", stage_names("draw", True))

    def test_derived_phone_inputs_and_cad(self):
        full, preview = viewer_files(True), viewer_files(False)
        self.assertEqual((len(full), len(preview)), (56, 50))
        self.assertEqual(len([f for f in preview if f.startswith("references/phone/")]), 18)
        self.assertIn("reports/project-references.json", preview)
        self.assertEqual(full - preview, stage_names("step", True))

    def test_reject_linked_nested_existing_or_repeated_inputs(self):
        root = self.root
        linked = root / "dangling"
        linked.symlink_to(root / "absent")
        for outputs in ([linked], [root], [root / "new", root / "new/site"]):
            with self.assertRaises(ValueError):
                separate(outputs, [])
        with self.assertRaises(ValueError):
            separate([root / "outside/site"], [root / "outside"])
        with self.assertRaises(ValueError):
            pairs(["shape=" + str(root)] * 2)
        with self.assertRaises(ValueError):
            tree(root)

    def test_receipts(self):
        receipt = self.root / "input"
        (self.root / "part").write_bytes(b"installed")
        line = digest(b"installed") + "  ./model/part\n"
        receipt.write_text(line)
        dependencies(receipt, {"part"}, self.root)
        (self.root / "part").write_bytes(b"old")
        with self.assertRaises(ValueError):
            dependencies(receipt, {"part"}, self.root)
        receipt.write_text(line * 2)
        with self.assertRaises(ValueError):
            listing(receipt)

    def test_no_resealing_stale_output(self):
        path = self.root / RECEIPT
        path.parent.mkdir()
        path.write_text(json.dumps({"mode": "preview", "version": 1}))
        with self.assertRaisesRegex(ValueError, "full project"):
            release(self.root)
        stamp = dict(mode="full", version=1, source_sha256="A", technical_inputs_sha256={}, products_sha256="B")
        path.write_text(json.dumps(stamp))
        with patch("package.source_digest", return_value="A"), patch("package.products", return_value=({}, "C")):
            with self.assertRaisesRegex(ValueError, "changed since generation"):
                release(self.root, verified=False)
        with patch("package.source_digest", return_value="changed"):
            with self.assertRaisesRegex(ValueError, "Different project source"):
                release(self.root)
        self.assertFalse((self.root / SEAL).exists())

    def test_installed_cad_hashes(self):
        hashes = dict.fromkeys(["vehicle.glb", "project-map.json", "parts/stl/hood/panels-hood.stl"], "new")
        native = {"reports/parts.json": "old", **{f"cad/{k}.step": "source" for k in MODULES}}
        inputs = {**hashes, "native/reports/parts.json": "old", "project/reports/parts.json": "parked",
                  **{k: v for k, v in native.items() if k.startswith("cad/")}}
        hashes["reports/parts.json"] = "parked"
        records = {}
        for name, count in CAD.items():
            file = f"cad/{name}.step"
            hashes[file] = "installed"
            ids = list(range(119, 119+count)) if name in ("carpet-and-pins", "floor-pins") else list(range(count))
            if name == "hood-assembly-119":
                ids[-1] = "panels-hood"
            records[name] = dict(component_ids=ids, file=file, sha256="installed")
        report = dict(inputs_sha256=inputs, wheel="factory20", units="mm", fit_verified=False,
                      unique_products=132, assemblies=records)
        steps(report, hashes, native)
        for key in ("vehicle.glb", "reports/parts.json", "cad/hood-assembly-119.step"):
            with self.assertRaises(ValueError):
                steps(report, {**hashes, key: "prior"}, native)

    def test_member_changes_and_fixed_zip_metadata(self):
        name = "sample"
        sample = self.root / "sample.txt"
        sample.write_bytes(b"checked")
        art = {"sample.txt": sample}
        outputs = []
        for i in (1, 2):
            dest = self.root / str(i)
            dest.mkdir()
            os.utime(sample, (10**9 * i,) * 2)
            outputs.append(archive(dest, name, art, True))
        self.assertEqual(*map(digest, outputs))
        with ZipFile(outputs[0]) as z:
            self.assertEqual(z.read("sample/" + SEAL), manifest(art))
        sample.write_bytes(b"changed")
        with self.assertRaises(ValueError):
            archive(dest, name, art, False)
        with self.assertRaises(ValueError):
            manifest({"../leak": b"x"})
        with self.assertRaises(ValueError):
            manifest({"a": b"x", "A": b"y"})

    def test_all_download_names_and_readback(self):
        singles, sets = DOWNLOADS["SINGLE"], DOWNLOADS["SETS"]
        art = {"project-map.json": b"map"}
        for name in singles.values():
            file = self.root / Path(name).name
            file.write_bytes(name.encode())
            art[name] = file
        for paths in sets.values():
            for key in paths:
                art.setdefault(key + ("test" if key.endswith("/") else ""), key.encode())
        dest = self.root / "downloads"
        dest.mkdir()
        with redirect_stdout(StringIO()):
            for create in (True, False):
                DOWNLOADS["download_files"](art, dest, create)
        self.assertEqual(len(tree(dest)), 13)
        for filename in sets:
            base = Path(filename).stem + "/"
            with ZipFile(dest / filename) as z:
                self.assertEqual(z.read(base + "project-map.json"), b"map")
                self.assertIn(b"non-commercial", z.read(base + "README.txt"))
        (dest / "Polestar-2.glb").write_bytes(b"native")
        with self.assertRaises(ValueError):
            DOWNLOADS["download_files"](art, dest, False)


if __name__ == "__main__":
    main()
