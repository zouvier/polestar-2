"""Two left door crops in one rigid print frame, cut from the installed millimetre solids."""

from xml.etree import ElementTree as ET
from zipfile import ZipFile, ZipInfo, ZIP_DEFLATED
import zlib

import manifold3d as man
import numpy as np
import trimesh

from p2_geometry import require, solid, weld
from project_profile_model import facets, read, write

ORIGIN = (2370, -940, 697)
SPANS = (150, 110, 100)


def assembly(template, path, crops, meta):
    # Keep the same single build item, child assembly names and shared
    # coordinates as the vehicle exporter. Never auto-centre the two skins.
    model = ET.Element("model", {
        "unit": "millimeter", "xml:lang": "en-US",
        "xmlns": "http://schemas.microsoft.com/3dmanufacturing/core/2015/02",
    })
    ET.SubElement(model, "metadata", name="Title").text = "P2 MY24 PPP | separate components"
    ET.SubElement(model, "metadata", name="Description").text = (
        "Reconstructed vehicle in a shared coordinate system. Physical fit unverified. Scale 1. "
        + meta["model_use"] + " " + meta["project_url"]
    )
    resources = ET.SubElement(model, "resources")
    palette = ET.SubElement(resources, "basematerials", id="1")
    ET.SubElement(palette, "base", name="Magnesium", displaycolor="#bdc4cbFF")
    for i, (row, mesh) in enumerate(crops, 2):
        obj = ET.SubElement(resources, "object", id=str(i), type="model", name=row["component"],
                            partnumber=row["component_id"], pid="1", pindex="0")
        m = ET.SubElement(obj, "mesh")
        verts = ET.SubElement(m, "vertices")
        for x, y, z in mesh.vertices:
            ET.SubElement(verts, "vertex", x=str(x), y=str(y), z=str(z))
        faces = ET.SubElement(m, "triangles")
        for a, b, c in mesh.faces:
            ET.SubElement(faces, "triangle", v1=str(a), v2=str(b), v3=str(c))
    groups = [(r["assembly"], [i]) for i, (r, _) in enumerate(crops, 2)]
    for i, (name, links) in enumerate(groups + [("P2 MY24 | reference", [4, 5])], 4):
        obj = ET.SubElement(resources, "object", id=str(i), name=name, type="model")
        parts = ET.SubElement(obj, "components")
        for link in links:
            ET.SubElement(parts, "component", objectid=str(link))
    ET.SubElement(ET.SubElement(model, "build"), "item", objectid="6")
    with ZipFile(template) as base, ZipFile(path, "x") as out:
        for name in ("[Content_Types].xml", "_rels/.rels"):
            out.writestr(ZipInfo(name), base.read(name), ZIP_DEFLATED)
        xml = ET.tostring(model, encoding="utf-8", xml_declaration=True)
        out.writestr(ZipInfo("3D/3dmodel.model"), xml, ZIP_DEFLATED)


def door_gap(project, bundle, root, run):
    folder = root / "parts/door-gap-proof"
    folder.mkdir(parents=True)
    window = man.Manifold.cube(SPANS).translate(ORIGIN)
    bodies, crops, rows = [], [], []
    for end in ("front", "rear"):
        row = project.rows[f"panels-{end}-door-l"]
        installed = facets(project.bundle / row["stl"])
        indices = np.arange(installed.size // 3).reshape(-1, 3)
        original = solid(*weld(installed.reshape(-1, 3), indices))
        clip = (original ^ window).translate(tuple(-n for n in ORIGIN))
        require(clip.status() == man.Error.NoError and len(clip.decompose()) == 1, "Fragmented door crop")
        raw = clip.to_mesh64()
        # Use precisely the same rounded vertices in all three formats.
        points = raw.vert_properties[:, :3].astype("<f4")
        body = solid(points, raw.tri_verts)
        require(body.genus() == 0 and len(body.decompose()) == 1, "Invalid rounded crop")
        mesh = trimesh.Trimesh(points, raw.tri_verts, process=False)
        require(mesh.is_volume and mesh.area_faces.min() > 0, "Collapsed door edge")
        bodies.append(body)
        crops.append((row, mesh))
        header = b"P2 MY24 | mm | reconstructed display model | no physical fit validation"
        data = header.ljust(80, b"\0") + mesh.export(file_type="stl")[80:]
        (folder / (row["assembly_id"] + ".stl")).write_bytes(data)
        # The disposable selector now holds the two local crops alone.
        (bundle / row["stl"]).write_bytes(data)
        rows.append(dict(row, stl_crc32=zlib.crc32(data), geometry={
            "triangles": len(mesh.faces), "min_mm": mesh.bounds[0].tolist(), "max_mm": mesh.bounds[1].tolist(),
        }))
    gap = bodies[0].min_gap(bodies[1], 20)
    require(0 < gap < 20, "Unresolved left door gap")
    assembly(root / "gauges/door-right/gauge.3mf", folder / "both-edges-mm.3mf", crops, project.doc["extras"])
    report = bundle / "reports/parts.json"
    write(report, dict(read(report), components=rows, component_count=2))
    run("section", "--bundle", bundle, "--assembly", "all", "--axis", "z", "--at", 50,
        "--out", folder / "mid-height.dxf")
    write(folder / "origin.json", {
        "scale": 1, "units": "mm", "vehicle_point_equals_print_point_plus_mm": ORIGIN,
        "crop_spans_mm": SPANS, "members": [row["component"] for row in rows],
        "digital_minimum_separation_mm": gap, "fit_verified": False, "inputs_sha256": project.inputs,
        "purpose": "Left door crops from the installed project solids. Preserve relative placement. "
                   "The gap, wall thicknesses and returns are estimates. Physical fit unverified.",
    })
    print(f"Left door crops: {gap:.6f} mm digital minimum separation")
