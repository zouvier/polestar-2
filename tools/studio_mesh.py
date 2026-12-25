"""Read the C++ exporter's glTF positions, corner normals and colors in Blender.

Join only identical position triples within the same product. Per-corner data
preserves split normals and tones without opening seams at material creases.
"""

import json
import struct
import bpy
import numpy as np


def install_repeat(tree, shader, image, base):
    """Use the GLB's packed sRGB repeat and corner coordinates."""
    uv = tree.nodes.new("ShaderNodeUVMap")
    uv.uv_map = "Zinc"
    uv.location = (-1090.0, -110.0)
    tex = tree.nodes.new("ShaderNodeTexImage")
    tex.image = image
    tex.extension = "REPEAT"
    tex.interpolation = "Linear"
    tex.location = (-840.0, -110.0)
    tree.links.new(uv.outputs["UV"], tex.inputs["Vector"])
    mul = tree.nodes.new("ShaderNodeMixRGB")
    mul.blend_type = "MULTIPLY"
    mul.inputs[0].default_value = 1.0
    mul.inputs[1].default_value = base
    mul.location = (-210.0, 350.0)
    socket = shader.inputs["Base Color"]
    if socket.links:
        tree.links.new(socket.links[0].from_socket, mul.inputs[1])
    tree.links.new(tex.outputs["Color"], mul.inputs[2])
    tree.links.new(mul.outputs["Color"], socket)
    bump = tree.nodes.new("ShaderNodeBump")
    bump.inputs["Distance"].default_value = 0.000105
    bump.inputs["Strength"].default_value = 0.8
    bump.location = (-360.0, -200.0)
    tree.links.new(tex.outputs["Color"], bump.inputs["Height"])
    tree.links.new(bump.outputs["Normal"], shader.inputs["Normal"])


def hide_grain(tree, shader, base, cloth):
    """Very small shading relief in metres, independent of import scale and pose."""
    tex = tree.nodes.new("ShaderNodeTexCoord")
    tex.location = (-1140.0, -530.0)
    noise = tree.nodes.new("ShaderNodeTexNoise")
    noise.noise_dimensions = "3D"
    noise.inputs["Scale"].default_value = 2970.0 if cloth else 1560.0
    noise.inputs["Detail"].default_value = 2.1
    noise.inputs["Roughness"].default_value = 0.59
    noise.location = (-920.0, -530.0)
    tree.links.new(tex.outputs["Object"], noise.inputs["Vector"])
    # Use the same grain on each leather panel. Stack the existing
    # perforation relief above it when the insert carries a repeat.
    bump = tree.nodes.new("ShaderNodeBump")
    bump.inputs["Distance"].default_value = 0.000088 if cloth else 0.000042
    bump.inputs["Strength"].default_value = 0.78 if cloth else 0.55
    bump.location = (-610.0, -530.0)
    tree.links.new(noise.outputs["Fac"], bump.inputs["Height"])
    normal = shader.inputs["Normal"]
    if normal.links:
        normal = normal.links[0].from_node.inputs["Normal"]
    tree.links.new(bump.outputs["Normal"], normal)
    if cloth:
        socket = shader.inputs["Base Color"]
        shader.inputs["Sheen Weight"].default_value = 0.161
        shader.inputs["Sheen Roughness"].default_value = 0.65
        adjust = tree.nodes.new("ShaderNodeMapRange")
        adjust.inputs["To Min"].default_value = 0.41
        adjust.inputs["To Max"].default_value = 1.59
        adjust.location = (-490.0, -70.0)
        tree.links.new(noise.outputs["Fac"], adjust.inputs["Value"])
        color = tree.nodes.new("ShaderNodeMixRGB")
        color.blend_type = "MULTIPLY"
        color.inputs[0].default_value = 1.0
        color.inputs[1].default_value = base
        if socket.links:
            tree.links.new(socket.links[0].from_socket, color.inputs[1])
        tree.links.new(adjust.outputs["Result"], color.inputs[2])
        color.location = (-185.0, 230.0)
        tree.links.new(color.outputs["Color"], socket)


def packed_images(tree, raw, offset):
    from pathlib import Path
    import tempfile

    result = []
    with tempfile.TemporaryDirectory() as temp:
        for entry in tree.get("images", []):
            name = entry["name"]
            if (
                name not in ("perforated", "cushion", "headrest", "yoke")
                or entry.get("mimeType") != "image/png"
            ):
                raise ValueError("Unexpected cabin texture")
            view = tree["bufferViews"][entry["bufferView"]]
            start = offset + view["byteOffset"]
            file = Path(temp) / (name + ".png")
            file.write_bytes(raw[start : start + view["byteLength"]])
            image = bpy.data.images.load(str(file))
            image.colorspace_settings.name = "sRGB"
            image.pack()
            image.filepath_raw = "//layers/trim/" + file.name
            result.append(image)
    return result


def material(description, colored, image):
    m = bpy.data.materials.new(description["name"] + (" · tone" if colored else ""))
    if bpy.app.version < (5, 0, 0):
        m.use_nodes = True
    tree = m.node_tree
    p = tree.nodes.get("Principled BSDF")
    cfg = description["pbrMetallicRoughness"]
    m.diffuse_color = cfg["baseColorFactor"]
    m.metallic = cfg["metallicFactor"]
    m.roughness = cfg["roughnessFactor"]
    p.inputs["Base Color"].default_value = cfg["baseColorFactor"]
    p.inputs["Metallic"].default_value = m.metallic
    p.inputs["Roughness"].default_value = m.roughness
    p.inputs["Alpha"].default_value = cfg["baseColorFactor"][3]
    if colored:
        color = tree.nodes.new("ShaderNodeVertexColor")
        color.layer_name = "Tone"
        color.location = (-640.0, 270.0)
        product = tree.nodes.new("ShaderNodeMixRGB")
        product.blend_type = "MULTIPLY"
        product.inputs[0].default_value = 1.0
        product.inputs[1].default_value = cfg["baseColorFactor"]
        product.location = (-400.0, 270.0)
        tree.links.new(color.outputs["Color"], product.inputs[2])
        tree.links.new(product.outputs["Color"], p.inputs["Base Color"])
    if image is not None:
        install_repeat(tree, p, image, cfg["baseColorFactor"])
    if description["name"] in ("Zinc Nappa", "Zinc shoulder textile"):
        hide_grain(tree, p, cfg["baseColorFactor"], description["name"] == "Zinc shoulder textile")
    if "emissiveFactor" in description:
        p.inputs["Emission Color"].default_value = description["emissiveFactor"] + [1.0]
        p.inputs["Emission Strength"].default_value = 1.0
    return m


def read_glb(model):
    raw = model.read_bytes()
    tag, version, length, size, kind = struct.unpack_from("<4sIII4s", raw)
    data = 28 + size
    tree = json.loads(raw[20 : 20 + size])
    length_bin, kind_bin = struct.unpack_from("<I4s", raw, data - 8)
    if (
        (tag, version, kind, length, kind_bin, length_bin)
        != (b"glTF", 2, b"JSON", len(raw), b"BIN\0", len(raw) - data)
        or tree["extras"]["units"] != "metre"
        or tree["extras"]["axes"] != "source(X,Y,Z) to glTF(X,Z,-Y)"
        or tree["extras"]["fit_verified"] is not False
        or any({"scale", "rotation", "matrix", "translation"} & n.keys() for n in tree["nodes"])
    ):
        raise ValueError("Expected unposed p2 vehicle.glb in metres")

    images = packed_images(tree, raw, data)

    def read(index, desc):
        dtype, width, normalized, elem = {
            5126: ("<f4", 3, False, "VEC3"),
            "uv": ("<f4", 2, False, "VEC2"),
            5125: ("<u4", 1, False, "SCALAR"),
            5121: ("u1", 4, True, "VEC4"),
        }[desc]
        if desc == "uv":
            desc = 5126
        a = tree["accessors"][index]
        v = tree["bufferViews"][a["bufferView"]]
        count = width * a["count"]
        if (
            a["type"] != elem
            or a["componentType"] != desc
            or a.get("byteOffset", 0) != 0
            or a.get("normalized", False) != normalized
            or "byteStride" in v
            or v["buffer"] != 0
            or v["byteLength"] != np.dtype(dtype).itemsize * count
        ):
            raise ValueError("Unexpected P2 accessor")
        rows = np.frombuffer(raw, dtype=dtype, count=count, offset=data + v.get("byteOffset", 0))
        return rows.reshape(-1, width) if width > 1 else rows

    def xyz(data):
        z = data[:, [0, 2, 1]].copy(order="C")
        z[:, 1] *= -1.0
        z[z == 0] = 0.0
        return z

    for node in tree["nodes"]:
        if "mesh" not in node:
            continue
        (primitive,) = tree["meshes"][node["mesh"]]["primitives"]
        if primitive.get("mode", 4) != 4:
            raise ValueError("Expected triangles")
        a = primitive["attributes"]
        positions = xyz(read(a["POSITION"], 5126))
        normals = xyz(read(a["NORMAL"], 5126))
        colors = read(a["COLOR_0"], 5121) if "COLOR_0" in a else None
        ids = read(primitive["indices"], 5125)
        uv = read(a["TEXCOORD_0"], "uv") if "TEXCOORD_0" in a else None
        style = tree["materials"][primitive["material"]]
        repeat = style["pbrMetallicRoughness"].get("baseColorTexture")
        image = images[tree["textures"][repeat["index"]]["source"]] if repeat else None
        yield node["extras"], positions, normals, colors, ids, style, uv, image


def install(scene, path):
    materials = {}
    counts = [0, 0, 0]
    for meta, points, normals, colors, triangles, style, uv, image in read_glb(path):
        name = meta["component"]
        token = meta["component_id"]
        _, i, inv = np.unique(points.view("V12").ravel(), return_index=True, return_inverse=True)
        xyz = np.ascontiguousarray(points[i])
        ids = np.ascontiguousarray(inv.ravel()[triangles], dtype=np.int32)
        k = len(ids) // 3
        m = bpy.data.meshes.new(name)
        m.vertices.add(len(xyz))
        m.vertices.foreach_set("co", xyz.ravel())
        m.loops.add(len(ids))
        m.loops.foreach_set("vertex_index", ids)
        m.polygons.add(k)
        m.polygons.foreach_set("loop_start", np.arange(0, len(ids), 3, dtype=np.int32))
        m.update(calc_edges=True)
        m.polygons.foreach_set("use_smooth", np.ones(k, dtype=bool))
        m.normals_split_custom_set(normals[triangles].tolist())
        if colors is not None:
            shade = m.color_attributes.new(name="Tone", type="FLOAT_COLOR", domain="CORNER")
            shade.data.foreach_set("color", np.asarray(colors[triangles], dtype=np.float32).ravel() / 255.0)
        if uv is not None:
            layer = m.uv_layers.new(name="Zinc")
            values = uv[triangles].copy()
            values[:, 1] = 1.0 - values[:, 1]
            layer.uv.foreach_set("vector", values.ravel())
        idx = (style["name"], colors is not None, image)
        if idx not in materials:
            materials[idx] = material(style, colors is not None, image)
        m.materials.append(materials[idx])
        if m.validate(verbose=True, clean_customdata=False):
            raise ValueError("Blender altered " + token)
        obj = bpy.data.objects.new(name, m)
        for key, value in meta.items():
            obj[key] = value
        scene.collection.objects.link(obj)
        counts[0] += 1
        counts[1] += len(xyz)
        counts[2] += k
        if counts[0] % 500 == 0:
            print("Blender import", counts, flush=True)
    print("Assembled solids, unique positions, triangles", counts, flush=True)
    bpy.context.view_layer.update()
