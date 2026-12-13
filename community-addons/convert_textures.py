#!/usr/bin/env python3
"""Match Rice replacements to original US 1.0 ROM textures and build an RT64 pack.

Original texture bytes are used locally for identification only. The output
contains replacement artwork and a hash database, never extracted ROM assets.
"""
import ctypes
from collections import Counter
import hashlib
import json
from pathlib import Path
import sys
import yaml

ROOT = Path(__file__).resolve().parent
VENDOR = ROOT / "vendor"
FORMATS = {"rgba16": (0, 2), "ia16": (3, 2), "ia8": (3, 1), "ia4": (3, 0),
           "i4": (4, 0), "i8": (4, 1), "ci4": (2, 0), "ci8": (2, 1)}


def main():
    rom = (ROOT / "sssv.n64.us.1.0.z64").read_bytes()
    if hashlib.sha1(rom).hexdigest() != "e5e09205aa743a9e5043a42df72adc379c746b0b":
        raise SystemExit("Expected the supported US 1.0 ROM")
    sys.path.insert(0, str(VENDOR / "sssv/tools"))
    from rncu import RncUnpackerMethod1
    native = ctypes.CDLL(str(ROOT / "tools/texture_hash.so"))
    native.rice_crc.argtypes = [ctypes.c_char_p] + [ctypes.c_int] * 4
    native.rice_crc.restype = ctypes.c_uint32
    native.rt64_hash.argtypes = [ctypes.c_char_p] + [ctypes.c_int] * 8
    native.rt64_hash.restype = ctypes.c_uint64
    replacements = list((VENDOR / "texturepack/GLideNHQ").rglob("*.png"))
    wanted = {}
    for path in replacements:
        parts = path.stem.split("#")
        key = int(parts[1], 16), int(parts[2]), int(parts[3].split("_")[0])
        wanted.setdefault(key, []).append(path)
    matches = []
    visited = set()
    regions = [("ROM", rom)]

    def consider(data, width, height, fmt, size, label, rice_width=None, rice_height=None):
        stride = width << size >> 1
        count = stride * height
        if count > len(data) or stride < 4:
            return
        data = bytes(data[:count])
        rice_width = width if rice_width is None else rice_width
        rice_height = height if rice_height is None else rice_height
        identity = width, height, fmt, size, rice_width, rice_height, data
        if identity in visited:
            return
        visited.add(identity)
        key = native.rice_crc(data + bytes(4), rice_width, rice_height, size, stride), fmt, size
        for path in wanted.get(key, []):
            matches.append({"path": str(path.relative_to(VENDOR / "texturepack/GLideNHQ")),
                            "original": label, "width": width, "height": height,
                            "fmt": fmt, "size": size, "rice": f"{key[0]:08x}",
                            "rice_width": rice_width, "rice_height": rice_height,
                            "data": data})

    def image(data, width, height, fmt_name, label):
        if fmt_name not in FORMATS:
            return
        fmt, size = FORMATS[fmt_name]
        stride = width << size >> 1
        if stride == 0:
            return
        # Texture atlases in this game are commonly stacks of 16x16 or
        # 32x32 tiles, including fonts, pickups, HUD artwork and eye frames.
        for tile_height in sorted({height, width, 8, 16, 32, 64}):
            if tile_height > height:
                continue
            for offset in range(0, min(len(data), stride * height) - stride * tile_height + 1,
                                stride * tile_height):
                consider(data[offset:], width, tile_height, fmt, size, f"{label}+0x{offset:x}")
                # Older GLideN64 dumps sometimes omit the last row/column.
                # Identify that dump but retain the complete original image
                # for the port's renderer, which uses the full dimensions.
                if width > 8 and tile_height > 8:
                    for crop_w, crop_h in ((width-1, tile_height), (width, tile_height-1),
                                           (width-1, tile_height-1)):
                        consider(data[offset:], width, tile_height, fmt, size,
                                 f"{label}+0x{offset:x}", crop_w, crop_h)

    def walk(entries):
        for index, item in enumerate(entries):
            if isinstance(item, dict):
                if "subsegments" in item:
                    walk(item["subsegments"])
                if item.get("type") in FORMATS:
                    offset = item["start"]
                    image(rom[offset:], item["width"], item["height"], item["type"], item.get("name", str(offset)))
                continue
            if not isinstance(item, list) or len(item) < 3 or not isinstance(item[0], int):
                continue
            offset, kind, label = item[:3]
            if kind in FORMATS and len(item) >= 5:
                image(rom[offset:], item[3], item[4], kind, label)
            elif kind == "bin":
                next_offset = None
                for following in entries[index+1:]:
                    if isinstance(following, list) and isinstance(following[0], int):
                        next_offset = following[0]
                        break
                    if isinstance(following, dict) and isinstance(following.get("start"), int):
                        next_offset = following["start"]
                        break
                if next_offset is not None and 0 < next_offset - offset <= 65536:
                    raw = rom[offset:next_offset]
                    for fmt_name in ("rgba16", "i4", "i8"):
                        _, size = FORMATS[fmt_name]
                        for width in (8, 16, 32, 64):
                            height = len(raw) // (width << size >> 1)
                            if height:
                                image(raw, width, height, fmt_name, label)
            elif kind == "rnc":
                if rom[offset:offset+4] != b"RNC\x01":
                    continue
                data = bytes(RncUnpackerMethod1(rom[offset:]).unpack())
                regions.append((label, data))
                if len(item) >= 6 and item[3] in FORMATS:
                    image(data, item[4], item[5], item[3], label)
                elif len(item) >= 4 and item[3] == "regular":
                    for start in range(0, len(data)-2559, 2560):
                        image(data[start:start+2048], 32, 32, "rgba16", f"{label}+{start}")
                        image(data[start+2048:start+2560], 32, 32, "i4", f"{label}+{start+2048}")
                elif len(item) >= 4 and item[3] == "mipmap":
                    fmt_name = "ia16" if ".ia16" in label else "rgba16"
                    for start in range(0, len(data)-2743, 2744):
                        image(data[start:start+2048], 32, 32, fmt_name, f"{label}+{start}")

    document = yaml.safe_load((VENDOR / "sssv/sssv.us.yaml").read_text())
    walk(document["segments"])
    # The decomp labels this bank as I8 for extraction, but the level's
    # render tile reinterprets the same bytes as 32x32 I4 animation frames.
    image(rom[0x5449C0:0x546BC0], 32, 544, "i4", "img/water (render format)")
    if "--scan" in sys.argv:
        native.find_rice.argtypes = [ctypes.c_char_p] + [ctypes.c_int] * 5 + [
            ctypes.POINTER(ctypes.c_uint32), ctypes.c_int,
            ctypes.POINTER(ctypes.c_uint32), ctypes.POINTER(ctypes.c_uint32), ctypes.c_int]
        native.find_rice.restype = ctypes.c_int
        for fmt, size, dimensions in [(0, 2, [(32,32), (16,16)]),
                                       (4, 0, [(16,16), (32,32)]),
                                       (4, 1, [(8,8), (16,8), (16,16), (32,32), (32,31)])]:
            for width, height in dimensions:
                for label, raw in regions:
                    covered = {m["path"] for m in matches}
                    keys = [key for key, paths in wanted.items() if key[1:] == (fmt, size)
                            and any(str(p.relative_to(VENDOR / "texturepack/GLideNHQ")) not in covered for p in paths)]
                    if not keys:
                        break
                    values = (ctypes.c_uint32 * len(keys))(*(key[0] for key in keys))
                    offsets = (ctypes.c_uint32 * 256)()
                    which = (ctypes.c_uint32 * 256)()
                    count = native.find_rice(raw + bytes(4), len(raw), width, height, size, 8,
                                             values, len(keys), offsets, which, 256)
                    for i in range(count):
                        consider(raw[offsets[i]:], width, height, fmt, size, f"{label}+0x{offsets[i]:x} (scan)")
    output = ROOT / "texture-conversion"
    output.mkdir(exist_ok=True)
    report = [{k: v for k, v in m.items() if k != "data"} for m in matches]
    covered = {m["path"] for m in matches}
    report = {"matched_count": len(covered), "total": len(replacements), "matches": report,
              "unmatched": [str(p.relative_to(VENDOR / "texturepack/GLideNHQ"))
                            for p in replacements if str(p.relative_to(VENDOR / "texturepack/GLideNHQ")) not in covered]}
    (output / "matching-report.json").write_text(json.dumps(report, indent=2) + "\n")
    print(f"Matched {len(covered)} / {len(replacements)} replacement images in {len(matches)} original textures")
    print("Unmatched by directory:", dict(Counter(str(Path(p).parent) for p in report["unmatched"])))
    # Keep original bytes out of the JSON report and distributable artifacts.
    return native, matches, output


if __name__ == "__main__":
    main()
