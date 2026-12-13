#!/usr/bin/env python3
"""Build the matched JappaWakka artwork as a local RT64 DDS texture mod.

ROM bytes are read solely to identify textures. No original textures are
written into the resulting package. Run convert_textures.py --scan first
only when regenerating the matching report.
"""
import ctypes
import hashlib
import io
import json
from pathlib import Path
import re
import struct
import sys
import zipfile

from PIL import Image
import yaml

ROOT = Path(__file__).resolve().parent
VENDOR = ROOT / "vendor"
OUT = ROOT / "texture-conversion"


def dds(image):
    image = image.convert("RGBA")
    width, height = image.size
    levels = []
    while True:
        levels.append(image.tobytes())
        if image.size == (1, 1):
            break
        image = image.resize((max(1, image.width // 2), max(1, image.height // 2)), Image.Resampling.LANCZOS)
    header = b"DDS " + struct.pack("<7I", 124, 0x2100F, height, width, width * 4, 0, len(levels))
    header += bytes(44) + struct.pack("<II4s5I", 32, 4, b"DX10", 0, 0, 0, 0, 0)
    header += struct.pack("<5I", 0x401008, 0, 0, 0, 0)
    header += struct.pack("<5I", 28, 3, 0, 1, 1)  # RGBA8, Texture2D, straight alpha
    assert len(header) == 148
    encoded = header + b"".join(levels)
    decoded = Image.open(io.BytesIO(encoded)).convert("RGBA")
    assert decoded.size == (width, height) and decoded.tobytes() == levels[0]
    return encoded


def main():
    rom = (ROOT / "sssv.n64.us.1.0.z64").read_bytes()
    assert hashlib.sha1(rom).hexdigest() == "e5e09205aa743a9e5043a42df72adc379c746b0b"
    sys.path.insert(0, str(VENDOR / "sssv/tools"))
    from rncu import RncUnpackerMethod1
    native = ctypes.CDLL(str(ROOT / "tools/texture_hash.so"))
    for name, pointers, integers, result in [
        ("rice_crc", 1, 4, ctypes.c_uint32), ("rt64_hash", 1, 8, ctypes.c_uint64),
        ("rt64_hash_ci", 2, 7, ctypes.c_uint64), ("s2d_hash", 1, 4, ctypes.c_uint64),
    ]:
        func = getattr(native, name)
        func.argtypes = [ctypes.c_char_p] * pointers + [ctypes.c_int] * integers
        func.restype = result
    labels = {"ROM": [(0, False)], "img/water (render format)": [(0x5449C0, False)]}
    palettes = []

    def walk(entries):
        for item in entries:
            if isinstance(item, dict):
                if "subsegments" in item:
                    walk(item["subsegments"])
                if isinstance(item.get("start"), int) and "name" in item:
                    labels.setdefault(item["name"], []).append((item["start"], item.get("type") == "rnc"))
            elif isinstance(item, list) and len(item) >= 3 and isinstance(item[0], int):
                if item[1] == "palette":
                    palettes.append((item[2], item[0]))
                else:
                    labels.setdefault(item[2], []).append((item[0], item[1] == "rnc"))
    walk(yaml.safe_load((VENDOR / "sssv/sssv.us.yaml").read_text())["segments"])
    decompressed = {}

    def original(match):
        label = match["original"].removesuffix(" (scan)")
        pieces = label.split("+")
        offset = sum(int(piece, 16 if piece.startswith("0x") else 10) for piece in pieces[1:])
        stride = match["width"] << match["size"] >> 1
        for at, compressed in labels[pieces[0]]:
            if compressed:
                if at not in decompressed:
                    decompressed[at] = bytes(RncUnpackerMethod1(rom[at:]).unpack())
                raw = decompressed[at]
            else:
                raw = rom[at:]
            data = raw[offset:offset + stride * match["height"]]
            if len(data) == stride * match["height"] and native.rice_crc(
                data + bytes(4), match["rice_width"], match["rice_height"], match["size"], stride
            ) == int(match["rice"], 16):
                return data
        raise AssertionError((label, "Original checksum mismatch"))

    report = json.loads((OUT / "matching-report.json").read_text())
    entries, mapped, artifacts, seen = [], [], {}, {}

    def register(value, match, kind):
        if not value:
            return
        key = f"{value:016x}"
        target = "textures/" + str(Path(match["path"]).with_suffix(""))
        if key in seen:
            assert seen[key] == target, ("Conflicting replacements", key, target, seen[key])
            return
        seen[key] = target
        rice = Path(match["path"]).stem.split("#", 1)[1].split("_")[0].lower()
        entries.append({"hashes": {"rt64": key, "rice": rice}, "path": target})
        mapped.append({"rt64": key, "path": match["path"], "method": kind})

    for match in report["matches"]:
        width, height, fmt, size = (match[k] for k in ("width", "height", "fmt", "size"))
        data = original(match)
        row_bytes = width << size >> 1
        matching_palettes = [None]
        if fmt == 2:
            expected = int(Path(match["path"]).stem.split("#")[4].split("_")[0], 16)
            maximum = max(max(byte & 15, byte >> 4) for byte in data)
            label = match["original"].split("+")[0]
            candidates = [rom[at:at+32] for name, at in palettes
                          if (name == label or name.startswith(label + "/")) and native.rice_crc(
                              rom[at:at+36], maximum+1, 1, 2, 32) == expected]
            assert candidates, (match["path"], "Missing palette")
            # Rice ignores some trailing colors. Preserve all matching
            # palettes explicitly declared for this image by the decomp.
            matching_palettes = list(dict.fromkeys(candidates))
        # Include both load-block layouts used by the game. The TMEM stride
        # is part of RT64's hash; padded rows are also used for narrow sprites.
        lines = {(row_bytes + 7) // 8}
        if row_bytes < 64:
            lines.update(range((row_bytes + 7)//8, 9))
        for line in sorted(lines):
            for swapped in (0, 1):
                for palette in matching_palettes:
                    if palette is None:
                        value = native.rt64_hash(data, width, height, fmt, size, line, row_bytes, 5, swapped)
                    else:
                        value = native.rt64_hash_ci(data, palette, width, height, size, line, row_bytes, 5, swapped)
                    register(value, match, f"TMEM stride={line*8} oddSwap={swapped}")
        if fmt == 0 and size == 2:
            register(native.s2d_hash(data, width, height, fmt, size), match, "S2D whole image")
        source = VENDOR / "texturepack/GLideNHQ" / match["path"]
        image = Image.open(source).convert("RGBA")
        rw, rh = match["rice_width"], match["rice_height"]
        if (rw, rh) != (width, height):
            scale_x, scale_y = image.width / rw, image.height / rh
            if scale_x == scale_y and scale_x.is_integer():
                padded = Image.new("RGBA", (int(width*scale_x), int(height*scale_y)))
                padded.paste(image, (0, 0))
                image = padded
        target = "textures/" + str(Path(match["path"]).with_suffix(".dds"))
        artifacts[target] = dds(image)
    manifest = {
        "id": "jappawakka_sssv_hd", "version": "1.0.0", "game_id": "sssv",
        "display_name": "JappaWakka HD Textures", "minimum_recomp_version": "0.1.2",
        "authors": ["JappaWakka", "AonoZan", "sleekdigital", "DMA_Design"],
        "short_description": "High resolution textures converted for this PC port.",
        "description": "JappaWakka's Space Station Silicon Valley texture pack, locally converted to RT64. "
                       "189 of 194 images matched to the supported US ROM; five retain the original textures. "
                       "License: CC BY-NC-SA 4.0. Original credits are included in CREDITS.md.",
    }
    database = {"configuration": {"autoPath": "rice", "configurationVersion": 3, "hashVersion": 5,
                                  "defaultOperation": "preload", "defaultShift": "half"}, "textures": entries}
    artifacts["mod.json"] = (json.dumps(manifest, indent=2) + "\n").encode()
    artifacts["rt64.json"] = (json.dumps(database, indent=2) + "\n").encode()
    artifacts["CREDITS.md"] = ((VENDOR / "texturepack/README.md").read_text() +
        "\nLocal RT64 conversion from https://github.com/JappaWakka/n64-SS_SiliconValley-TexturePack\n"
        "Source commit: 23dff46fea181e4209b36b21fb2189ed32a9de8a\n"
        "Conversion changes: DDS mipmaps, RT64 texture mappings and missing-row padding.\n"
        "Converted artwork remains under CC BY-NC-SA 4.0.\n"
        "This package contains replacement artwork only; no extracted ROM assets.\n").encode()
    destination = OUT / "jappawakka_sssv.rtz"
    temporary = destination.with_suffix(".installing")
    with zipfile.ZipFile(temporary, "w", zipfile.ZIP_DEFLATED, compresslevel=6) as archive:
        for name, encoded in artifacts.items():
            archive.writestr(name, encoded)
    with zipfile.ZipFile(temporary) as archive:
        assert archive.testzip() is None
        assert len([name for name in archive.namelist() if name.endswith(".dds")]) == report["matched_count"]
        assert all(entry["path"] + ".dds" in archive.namelist() for entry in entries)
    temporary.replace(destination)
    validation = {"artwork_count": len(artifacts)-3, "rt64_mappings": len(entries),
                  "source_count": report["total"], "unmatched": report["unmatched"],
                  "dds_bytes_with_mipmaps": sum(len(b) for p, b in artifacts.items() if p.endswith(".dds")),
                  "package_sha256": hashlib.sha256(destination.read_bytes()).hexdigest(), "mappings": mapped}
    (OUT / "pack-report.json").write_text(json.dumps(validation, indent=2) + "\n")
    print(f"Built {destination}: {report['matched_count']} DDS images, {len(entries)} RT64 mappings, "
          f"{destination.stat().st_size / 1048576:.1f} MiB")


if __name__ == "__main__":
    main()
