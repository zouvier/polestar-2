"""Run misalignment controls on a generated model. No files are changed."""
from pathlib import Path
import argparse
import runpy

import numpy as np

from p2_geometry import glb


def main(root):
    check = runpy.run_path(str(Path(__file__).with_name("parking-check.py")))["check_front_seats"]
    bodies = {m.id: m.solid() for m in glb(root/"vehicle.glb") if m.id.startswith("front-bumper-")}
    for seat in check(bodies):
        if "corner" not in seat["socket"]:
            continue
        origin, axis = np.array(seat["origin_mm"]), np.array(seat["axis"])
        across = np.cross([0., 0., 1.], axis)
        parts = [seat["face"], seat["socket"], *(s["host"] for s in seat["supports"])]

        def reject(moved, test):
            try:
                check(bodies | moved)
            except ValueError as exc:
                if exc.args[0][0] not in moved:
                    raise
                print("Rejected", test, exc.args[0][1])
            else:
                raise AssertionError("Accepted "+test)

        for name in parts:
            part = bodies[name]
            reject({name: part.translate(.21*across)}, name+" shift")
            tilt = part.translate(-origin).rotate([0., 0., 7.]).translate(origin)
            reject({name: tilt}, name+" tilt")
        reject({name: bodies[name].translate(8.*across) for name in parts}, seat["face"]+" whole stack")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("root", type=Path)
    main(parser.parse_args().root)
