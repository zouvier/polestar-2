"""Check encoded Zinc repeats against the model, its cabin and the stock finish."""

from collections import Counter
from pathlib import Path
import hashlib
import json
import mmap
import struct
import sys
from io import BytesIO

import numpy as np
from PIL import Image


def require(ok, message):
    if not ok:
        raise ValueError(message)


def repeats(folder):
    result = {}
    dots = {}
    for role in ("perforated", "cushion"):
        payload = (folder / (role + ".png")).read_bytes()
        with Image.open(BytesIO(payload)) as tile:
            require(tile.size == (512, 512) and tile.mode == "L" and tile.format == "PNG", role)
            raster = np.asarray(tile)
        # Sample all hole axes independently, including staggered rows near
        # the tile edges. A light band must suppress a hole all the way round.
        rows, cols = np.indices((24, 20))
        cx = ((cols + 0.25 + 0.5 * (rows % 2)) * 512 / 20).astype(int)
        cy = ((rows + 0.5) * 512 / 24).astype(int)
        centres = raster[cy, cx]
        require(np.all((centres < 85) | (centres > 245)), role + " partial perforation")
        dots[role] = int(np.sum(centres < 85))
        require(np.all(raster[cy, (cx + 9) % 512] > 243), role + " spacing")
        result[role] = payload
    require(dots["cushion"] == 480 and 275 <= dots["perforated"] <= 330, "Incorrect smooth bands")
    for name, size in [("headrest", (1024, 1024)), ("yoke", (2048, 1024))]:
        payload = (folder / (name + ".png")).read_bytes()
        with Image.open(BytesIO(payload)) as tile:
            require(tile.size == size and tile.mode == "L" and tile.format == "PNG", name)
            raster = np.asarray(tile)
        # Both surfaces end in a smooth return. Check the entire rim and
        # clear corners, not only the centre of the photographed pattern.
        require(np.min(raster[:48, :]) > 245 and np.min(raster[-40:, :]) > 245, name + " end margin")
        require(np.min(raster[:, :68]) > 245 and np.min(raster[:, -68:]) > 245, name + " side margin")
        require(np.min(raster[:210, :280]) > 245 and np.min(raster[:210, -280:]) > 245, name + " corner")
        require(
            0.04 < np.mean(raster[320:705, size[0] // 2 - 280 : size[0] // 2 + 280] < 160) < 0.16,
            name + " face density",
        )
        result[name] = payload
    return result, dots


def meshes(file, tiles, zinc):
    result = {}
    details = Counter()
    with file.open("rb") as f, mmap.mmap(f.fileno(), 0, access=mmap.ACCESS_READ) as b:
        n = struct.unpack_from("<I", b, 12)[0]
        tree = json.loads(b[20 : 20 + n])
        origin = n + 28

        def block(index):
            view = tree["bufferViews"][index]
            start = origin + view.get("byteOffset", 0)
            return b[start : start + view["byteLength"]]

        def coords(index, width):
            desc = tree["accessors"][index]
            require(desc["componentType"] == 5126 and desc["type"] == "VEC" + str(width), "Bad UV format")
            return np.frombuffer(block(desc["bufferView"]), "<f4").reshape(desc["count"], width)

        images = tree.get("images", [])
        require(len(images) == (len(tiles) if zinc else 0), "Unexpected image count")
        for img in images:
            require(
                img["mimeType"] == "image/png" and block(img["bufferView"]) == tiles[img["name"]],
                "Changed embedded mask",
            )
        for item in tree["nodes"]:
            if "mesh" not in item:
                continue
            key = item["extras"]["component_id"]
            role = item["extras"]["finish_role"]
            prim = tree["meshes"][item["mesh"]]["primitives"][0]
            attr = prim["attributes"]
            tex = tree["materials"][prim["material"]]["pbrMetallicRoughness"].get("baseColorTexture")
            mapped = role in tiles
            tile = item["extras"].get("trim_tile")
            require((tile in tiles) == mapped, key + " missing or unexpected mapping")
            require(
                ("TEXCOORD_0" in attr) == mapped and bool(tex) == (zinc and mapped),
                key + " texture assignment",
            )
            thread = "wing fell" in item["name"] or "wing stitch" in item["name"]
            if role == "nap" or thread:
                require(role == ("stitch" if thread else "nap"), key + " detail finish")
                material = tree["materials"][prim["material"]]["name"]
                expected = "Zinc thread" if thread else "Zinc shoulder textile"
                require((material == expected) == zinc, key + " seat material")
                info = tree["accessors"][attr["COLOR_0"]]
                require(
                    info["normalized"] and info["type"] == "VEC4" and info["componentType"] == 5121,
                    key + " colour encoding",
                )
                shade = np.frombuffer(block(info["bufferView"]), np.uint8).reshape(-1, 4)
                require(
                    len(shade) == tree["accessors"][attr["POSITION"]]["count"]
                    and np.all(shade[:, 3] == 255)
                    and np.all(shade[:, 0:1] == shade[:, 0:3]),
                    key + " seat tone",
                )
                require(
                    set(np.unique(shade[:, 0])) == ({49, 255} if thread else {188}),
                    key + " lost stitch recess or shoulder tint",
                )
                details[role] += 1
            if "lumbar insert" in item["name"]:
                require(role == "cushion", key + " lumbar perforation")
                details["lumbar"] += 1
            if not mapped:
                continue
            if tex:
                image = images[tree["textures"][tex["index"]]["source"]]
                require(image["name"] == tile, key + " wrong mask")
            p = coords(attr["POSITION"], 3).astype(float) * 1000
            uv = coords(attr["TEXCOORD_0"], 2)
            x, z, ny = p.T
            upright = role == "perforated" or item["name"].startswith("Backrest")
            a = np.deg2rad(18)
            t = z * np.cos(a) + x * np.sin(a) if upright else x
            if "lumbar insert" in item["name"]:
                a = abs(abs(ny) - 379.0)
                expected = np.column_stack(
                    (0.79 * a - 0.614 * (0.975 * x - 0.221 * z), -(0.975 * z + 0.221 * x))
                )
                err = np.max(np.abs(uv * np.array([47.2, 49.44]) - expected))
            elif tile in ("headrest", "yoke"):
                w, h, top = (240, 200, 1240) if tile == "headrest" else (480, 240, 1060)
                require(np.min(uv) > 0 and np.max(uv) < 1, key + " chart bounds")
                y = -ny - np.copysign(379.0, -ny)
                err = np.max(np.abs(uv * np.array([w, h]) - np.stack([w / 2 + y, top - z], axis=1)))
            else:
                err = np.max(np.abs(uv * np.array([47.2, 49.44]) + np.stack([ny, t], axis=1)))
            require(err < 0.0005, key + " trim projection")
            result[key] = dict(
                role=role,
                tile=tile,
                vertices=len(uv),
                max_uv_roundoff_mm=float(err),
                sha256=hashlib.sha256(uv.tobytes()).hexdigest(),
            )
    require(details == {"nap": 12, "stitch": 8, "lumbar": 4}, details)
    return result


def main(root):
    tiles, dots = repeats(root / "layers" / "trim")
    zinc = json.loads((root / "reports" / "dimensions.json").read_bytes())["appearance"]["seats"] == "zinc"
    parts = meshes(root / "layers" / "cabin.glb", tiles, zinc)
    require(parts == meshes(root / "vehicle.glb", tiles, zinc), "Cabin and vehicle repeats disagree")
    counts = Counter(v["role"] for v in parts.values())
    require(counts == {"perforated": 18, "cushion": 20}, counts)
    assigned = Counter(v["tile"] for v in parts.values())
    require(assigned == {"perforated": 12, "cushion": 20, "headrest": 2, "yoke": 4}, assigned)
    out = root / "reports" / "tests"
    out.mkdir(exist_ok=True)
    report = dict(
        zinc=zinc,
        fit_verified=False,
        component_counts=counts,
        holes_per_repeat=dots,
        components=parts,
        scope="Appearance and texture encoding only. Pattern repeats estimated from photographs.",
    )
    (out / "trim-check.json").write_text(json.dumps(report, indent=2) + "\n")
    print(
        "Zinc" if zinc else "Cloth",
        len(parts),
        "inserts",
        sum(p["vertices"] for p in parts.values()),
        "mapped vertices",
        dots,
    )


if __name__ == "__main__":
    main(Path(sys.argv[1]))
