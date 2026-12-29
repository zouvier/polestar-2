"""Package indexed mm solids. Base colours only. Use the GLB for the finish."""
from collections import defaultdict
from html import escape
from xml.etree import ElementTree as ET
from zipfile import ZIP_DEFLATED, ZipFile, ZipInfo

import numpy as np
from scipy.spatial import cKDTree

from p2_geometry import require
from project_solid_mesh import compact, stl_points


MODEL = "3D/3dmodel.model"
NS = "http://schemas.microsoft.com/3dmanufacturing/core/2015/02"
NOTICE = ("Unofficial digital twin. For non-commercial education and prototype evaluation only. "
          "Physical fit unverified. No asset license granted. https://github.com/zouvier/polestar-2")


def header(name, scale):
    return (f'<?xml version="1.0" encoding="UTF-8"?>\n<model unit="millimeter" xml:lang="en-US" '
            f'xmlns="{NS}">\n<metadata name="Title">{name}</metadata>\n'
            f'<metadata name="Description">Estimated geometry. Scale factor {scale:.17g}. '
            f'{NOTICE}</metadata>\n<resources>\n').encode()


def info(name):
    # Set the ZIP timestamp, flags and compression explicitly for repeat builds.
    tag = ZipInfo(name)
    tag.compress_type = ZIP_DEFLATED
    tag.create_system = 3
    tag.external_attr = 0o100644 << 16
    return tag


def package(native, dest, emit):
    # Reuse the project's standard relationships, content types and palette.
    # Do not copy the original model payload or any source mesh from the ZIP.
    src = native / "parts/P2-assembled-mm.3mf"
    dest.parent.mkdir(parents=True, exist_ok=True)
    with ZipFile(src) as source, ZipFile(dest, "x") as target:
        for path in ("[Content_Types].xml", "_rels/.rels"):
            target.writestr(info(path), source.read(path))
        with source.open(MODEL) as stream:
            data = stream.read(8192)
            palette = data[data.index(b"<basematerials"):data.index(b"</basematerials>")]
        palette += b'<base name="ZOUVIER" displaycolor="#ECEDEBFF"/>\n</basematerials>\n'
        with target.open(info(MODEL), "w") as stream:
            emit(stream.write, palette)


def mesh_xml(write, v, f, colors=None):
    write(b"<mesh><vertices>\n")
    # 17 significant figures recover the same mm value from XML even when
    # the importer reads a double instead of a binary32 STL coordinate.
    vertex = b'<vertex x="%.17g" y="%.17g" z="%.17g"/>\n'
    triangle = b'<triangle v1="%d" v2="%d" v3="%d"/>\n'
    painted = b'<triangle v1="%d" v2="%d" v3="%d" pid="1" p1="%d"/>\n'
    for i in range(0, len(v), 8192):
        write(b"".join(vertex % tuple(row) for row in v[i:i+8192].tolist()))
    write(b"</vertices><triangles>\n")
    for i in range(0, len(f), 8192):
        tri = f[i:i+8192]
        if colors is None:
            write(b"".join(triangle % tuple(row) for row in tri.tolist()))
        else:
            labeled = np.column_stack((tri, colors[i:i+8192]))
            write(b"".join(painted % tuple(row) for row in labeled.tolist()))
    write(b"</triangles></mesh></object>\n")


def finish(write, obj):
    write(f'</resources><build><item objectid="{obj}"/></build></model>\n'.encode())


def print_archive(native, path, x, f, denominator):
    name = f"MY24 P2 PPP | filled display print | 1:{denominator}"
    def emit(write, _):
        write(header(name, 1. / denominator))
        write(f'<object id="1" type="model" name="{name}">'.encode())
        mesh_xml(write, x, f)
        finish(write, 1)
    package(native, path, emit)


def materials(scene, key, slots, x, f):
    surfaces = scene.items(key)
    if len({s["material"] for s in surfaces}) == 1:
        return None
    # Material seams follow the nearest source face on estimated returns and
    # the small number of new intersection faces. Keep the actual owner ID.
    centroids, colors = [], []
    for s in surfaces:
        v, t = scene.read(s)
        centroids.append(v[t].mean(axis=1))
        colors.append(np.full(len(t), slots[s["material"]], dtype=int))
    nearest = cKDTree(np.vstack(centroids)).query(x[f].mean(axis=1))[1]
    return np.concatenate(colors)[nearest]


def assembly(native, scene, out, rows):
    def emit(write, palette):
        write(header("P2 MY24 PPP | parked components", 1.))
        write(palette)
        slots = {e.attrib["name"]: j for j, e in enumerate(ET.fromstring(palette))}
        current = 1
        groups = defaultdict(list)
        for row in rows:
            if not row["individual_stl"]:
                continue
            current += 1
            key = row["component_id"]
            groups[row["assembly"]].append(current)
            pts = stl_points((out / row["stl"]).read_bytes())
            x, f = compact(pts.reshape(-1, 3), np.arange(pts.size // 3).reshape(-1, 3))
            require(len(f) == row["geometry"]["triangles"], "3MF triangle count " + key)
            slot = slots[row["finish"]]
            write((f'<object id="{current}" type="model" name="{escape(row["component"])}" '
                   f'partnumber="{key}" pid="1" pindex="{slot}">').encode())
            mesh_xml(write, x, f, materials(scene, key, slots, x, f))
        require(len(groups) == 129 and current == 5397, "Unexpected parked assembly count")
        def component(name, links):
            nonlocal current
            current += 1
            write(f'<object id="{current}" type="model" name="{escape(name)}"><components>\n'.encode())
            for link in links:
                write(f'<component objectid="{link}"/>\n'.encode())
            write(b"</components></object>\n")
            return current
        links = [component(name, refs) for name, refs in sorted(groups.items())]
        finish(write, component("P2 MY24 | reference", links))
    package(native, out / "parts/P2-assembled-mm.3mf", emit)
