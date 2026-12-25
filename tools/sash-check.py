"""Inspect the separate door sashes and their trial clip joints from a vehicle export."""
import argparse
import json
from pathlib import Path
import numpy as np
from p2_geometry import glb, require, sha256

# Fixed assembly landmarks for regression only, never physical mounting points.
landmarks = {
    "front": [((2434., 767.901, 1076.), (-.055, 1., .303)),
              ((2468., 735.402, 1184.), (-.041, 1., .349)),
              ((2502., 695.799, 1292.), (-.025, 1., .409))],
    "rear": [((2576., 768.021, 1076.), (.043, 1., .282)),
             ((2586., 734.054, 1184.), (.060, 1., .341)),
             ((2596., 693.063, 1292.), (.085, 1., .407))],
}


def unit(v):
    return v / np.linalg.norm(v)


def check(path):
    objects = {o.id: o for o in glb(path) if o.id.startswith(("door-frames-", "door-hardware-"))}
    joints = []
    for end, samples in landmarks.items():
        for side in ("l", "r"):
            track = end+"-door-"+side

            def part(label, group="frames"):
                key = f"door-{group}-{end}-door-{label}-{side}"
                require(objects[key].track == track, "Incorrect parent on "+key)
                return objects[key].solid()

            post = part("sash-outer-pressing")
            cap = part("b-post-applique")
            rear = part("sash-closing-plate")
            require(post.genus() == cap.genus() == 3, "Expected three tab eyes and three apertures on "+track)
            for name in ("sash-inner-garnish", "waist-outer-pressing", "waist-closing-plate", "upper-moulding",
                         "header-reveal-strip", "belt-moulding", "mirror-triangle" if end == "front" else "quarter-applique"):
                require(part(name).genus() == 0, f"Unexpected topology {name}/{track}")
            mirror = np.array([1., -1. if side == "l" else 1., 1.])
            for k, (pt, slope) in enumerate(samples, 1):
                clip = part(f"post-clip-{k}", "hardware")
                require(clip.genus() == 1, "Clip lost its centre passage")
                n = unit(slope)
                u = unit(np.cross(n, [.31 if end == "front" else .093, 0., 1.]))
                v = np.cross(u, n)
                def point(x, y, z):
                    return mirror*(pt+x*u+y*n+z*v)

                # From the closing sheet to the face of the cover. A
                # missing return or a solid-filled tube changes the order.
                for s in (-1, 1):
                    a = point(s*2.76, -18., .3)
                    b = point(s*2.76, 12., .3)
                    hits = [len(shape.ray_cast(a, b)) for shape in (post, rear, cap, clip)]
                    require(hits == [0, 2, 2, 2], f"Clip core {track}/{k} {hits}")
                    for x, z in ((5.61, .17), (3.77, 6.83), (1.11, -7.3)):
                        require(len(post.ray_cast(point(x*s, -3., z), point(x*s, 3., z))) == 2,
                                f"Missing aperture land {track}/{k}")
                # The centre ray starts inside the flexible tooth, exits
                # it once and stays inside the open eye in the tab.
                for height, expected in ((0., [0, 1]), (3., [2, 0]), (-3., [2, 0])):
                    a, b = [point(x, -3.29, height) for x in (-1.21, 1.21)]
                    hits = [len(shape.ray_cast(a, b)) for shape in (cap, clip)]
                    require(hits == expected, f"Latch {track}/{k} at {height} {hits}")
                gaps = []
                for shape in (cap, post, rear):
                    require((clip ^ shape).is_empty(), "Clip penetration")
                    gaps.append(clip.min_gap(shape, 9.))
                require(.03 < min(gaps) and max(gaps[:2]) < .60 and gaps[2] > .75,
                        f"Retainer location {track}/{k} {gaps}")
                joints.append(dict(door=track, station=k, gap_to_tab_post_back_mm=gaps))
    return dict(fit_verified=False, scope="Static GLB section probes and clip engagement in the model only",
                glb_sha256=sha256(path), joints=joints)


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("root", type=Path)
    parser.add_argument("--out", type=Path)
    args = parser.parse_args()
    result = check(args.root/"vehicle.glb")
    out = args.out or args.root/"reports/tests/sash-check.json"
    out.parent.mkdir(parents=True, exist_ok=True)
    out.write_text(json.dumps(result, indent=2, allow_nan=False)+"\n")
    print(f"{len(result['joints'])} pillar clips passed the seat, aperture and capture checks")
