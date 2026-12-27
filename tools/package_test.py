"""Check the README's local guides in a source ZIP."""

import os
import subprocess
import sys
import unittest
from datetime import datetime
from pathlib import Path
from tempfile import TemporaryDirectory
from zipfile import ZipFile


class SourcePackageTest(unittest.TestCase):
    def test_linked_guides_without_unrelated_notes(self):
        tool = Path(__file__).resolve().with_name("package.py")
        with TemporaryDirectory() as folder:
            root = Path(folder)
            for name in ("config", "docs", "examples", "include", "src", "tests", "tools", "viewer"):
                (root / name).mkdir()
            for name in ("README.md", "LICENSE", "CMakeLists.txt", ".gitignore"):
                (root / name).touch()
            guides = {"CHANGELOG.md": b"# Changelog\n", "CONTRIBUTING.md": b"# Contributing\n"}
            for name, text in guides.items():
                (root / name).write_bytes(text)
            # A reproducible tar can leave source files dated at the Unix epoch.
            os.utime(root / "CHANGELOG.md", (0, 0))
            stamp = datetime(2024, 1, 2, 12).timestamp()
            os.utime(root / "CONTRIBUTING.md", (stamp, stamp))
            excluded = ("notes.md", ".github/pull_request_template.md", "docs/private/notes.md")
            for name in excluded:
                (root / name).parent.mkdir(exist_ok=True)
                (root / name).touch()
            subprocess.run(
                [sys.executable, str(tool), "pack", "--kind", "source"],
                cwd=root, check=True, stdout=subprocess.PIPE,
            )
            archive, = (root / "out").glob("*.zip")
            with ZipFile(archive) as z:
                for name, text in guides.items():
                    self.assertEqual(z.read(archive.stem + "/" + name), text)
                self.assertEqual(z.getinfo(archive.stem + "/CHANGELOG.md").date_time, (1980, 1, 1, 0, 0, 0))
                self.assertEqual(z.getinfo(archive.stem + "/CONTRIBUTING.md").date_time, (2024, 1, 2, 12, 0, 0))
                for name in excluded:
                    self.assertNotIn(archive.stem + "/" + name, z.namelist())


if __name__ == "__main__":
    unittest.main()
