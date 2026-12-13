#!/usr/bin/env python3
"""Build the local mod using the downloaded symbols and installed Clang."""
from pathlib import Path
import hashlib
import re
import os
import shutil
import subprocess
import struct
import tomllib

ROOT = Path(__file__).resolve().parent
VENDOR = ROOT.parent / "vendor"


def main():
    build = ROOT / "build"
    build.mkdir(exist_ok=True)
    spawn_source = (VENDOR / "sssv/src.us/overlay2_6D9330.c").read_text()
    spawn_start = spawn_source.index("Animal2 *spawn_animal(")
    spawn_end = spawn_source.index("\n}\n", spawn_start) + 3
    (build / "spawn_body.inc").write_text(spawn_source[spawn_start:spawn_end].replace(
        "Animal2 *spawn_animal(", "static Animal2 *selector_spawn_body(", 1).replace(
        "sp1C = D_803D5530 = gAnimalState.animals[slot].animal;",
        "sp1C = gAnimalState.animals[slot].animal; D_803D5530 = (Entity*)sp1C;").replace(
        "func_802DADA0_6EC450(gAnimalState.animals[slot].animal);",
        "func_802DADA0_6EC450((Entity*)gAnimalState.animals[slot].animal);"))
    billboard_source = (VENDOR / "sssv/src.us/overlay2_6AE5A0.c").read_text()
    patches = []
    for name in ("enqueue_dynamic_texture_billboard", "load_dynamic_texture_billboard_texture_pair"):
        start = billboard_source.index("void " + name + "(", billboard_source.index("// .text"))
        end = billboard_source.index("\n}\n", start) + 3
        body = billboard_source[start:end]
        if name == "enqueue_dynamic_texture_billboard":
            body = body.replace("void enqueue_dynamic_texture_billboard(", "void enqueue_dynamic_texture_billboard_6AE5A0(", 1)
            body = body.replace("    arg5->unk1++;", "    if (arg6 == OBJECT_SNOWBALL && category < 8 && ice_billboard_bank) category = 31;\n    arg5->unk1++;", 1)
        else:
            body = body.replace("    if (arg1 < 8) {", """    if (arg1 == 31 && ice_billboard_bank) {
        Gfx *extended = (*dl)++;
        extended->words.w0 = 0x6400002C;
        extended->words.w1 = 1;
        img1 = ice_billboard_bank + 6 * 2048;
        img2 = ice_billboard_bank + 8 * 2048 + 6 * 512;
    } else if (arg1 < 8) {""", 1)
            for image in ("img1", "img2"):
                body = body.replace(f"OS_K0_TO_PHYSICAL({image})", f"(arg1 == 31 && ice_billboard_bank ? (u32){image} : OS_K0_TO_PHYSICAL({image}))")
        patches.append("RECOMP_PATCH\n" + body)
    (build / "billboard_patches.inc").write_text("\n".join(patches))
    object_source = (VENDOR / "sssv/src.us/data/objects_7B9BD0.c").read_text()
    object_source = object_source[object_source.index("ObjectData D_803A8528_7B9BD8[] = {"):].split("\n};", 1)[0]
    rows = re.findall(r'^\s*\{\s*\w+,[^,]+,[^,]+,\s*([^,]+),\s*([^,]+),\s*([^,]+),', object_source, re.M)
    refs = []
    limits = [(0xC7A30,0xDD5C0), (0xDD5C0,0xE75B0), (0xE75B0,0xF1060),
              (0xF1060,0xFFD50), (0xFFD50,0x116BD0)]
    object_symbols = {}
    for row in rows:
        for symbol in row:
            match = re.fullmatch(r'D_(040[0-9A-F]{5})_([0-9A-F]+)', symbol.strip())
            if match:
                bank = next(i for i, (start, end) in enumerate(limits) if start <= int(match[2], 16) < end)
                address = int(match[1], 16)
                assert address not in object_symbols or object_symbols[address] == bank
                object_symbols[address] = bank
    # Source snapshots can add descriptors. Use the installed ROM's real
    # descriptor indices and match their graphics symbols to the source.
    object_rom = (ROOT.parent / "sssv.n64.us.1.0.z64").read_bytes()
    if hashlib.sha1(object_rom).hexdigest() != "e5e09205aa743a9e5043a42df72adc379c746b0b":
        raise SystemExit("Expected the US 1.0 ROM in community-addons/sssv.n64.us.1.0.z64")
    for index in range(247):
        for slot in range(3):
            address = struct.unpack_from(">I", object_rom, 0x7B9BD8 + index*0x9C + 4 + slot*4)[0]
            if address >> 24 == 4:
                bank = object_symbols[address]
                refs.append(f"    {{{index}, {slot}, {bank}, 0x{address:08X}}},")
    (build / "object_banks.inc").write_text("\n".join(refs) + "\n")
    source = (ROOT / "selector.c").read_text()
    hooks = list(dict.fromkeys(re.findall(r'RECOMP_HOOK(?:_RETURN)?\("([^"]+)"\)', source)))
    symbols = (VENDOR / "SSSVRecompSyms/sssv.us.syms.toml").read_text()
    for name in hooks:
        if f'name = "{name}"' not in symbols:
            raise SystemExit(f"Missing species routine: {name}")
    # A vanilla function regenerated for a hook must not call an unregistered
    # static helper. The official symbol snapshot omits several such helpers.
    sections = tomllib.loads(symbols)["section"]
    known = {f["vram"] for section in sections for f in section["functions"]}
    data = object_rom
    for section in sections:
        for function in section["functions"]:
            if function["name"] not in hooks:
                continue
            offset = section["rom"] + function["vram"] - section["vram"]
            for i, (word,) in enumerate(struct.iter_unpack(">I", data[offset:offset+function["size"]])):
                if word >> 26 == 3:
                    target = ((function["vram"] + i*4 + 4) & 0xF0000000) | ((word & 0x3FFFFFF) << 2)
                    if target not in known:
                        raise SystemExit(f"Unsafe hook {function['name']}: calls private helper 0x{target:08X}")
    shutil.copyfile(VENDOR / "MMRecompModTemplate/mod.ld", build / "mod.ld")
    command = [
        "clang", "-target", "mips", "-mips2", "-mabi=32", "-O2", "-G0",
        "-mno-abicalls", "-mno-odd-spreg", "-mno-check-zero-division",
        "-fomit-frame-pointer", "-fno-pic", "-fno-builtin", "-ffunction-sections",
        "-D_LANGUAGE_C", "-D_FINALROM", "-DF3DEX_GBI", "-DWIN32", "-DSSSV",
        "-DVERSION_US", "-DNDEBUG", "-nostdinc", "-Wall", "-Wextra",
        "-Wno-incompatible-library-redeclaration", "-Wno-unused-parameter",
        "-Wno-unused-variable", "-Wno-unknown-pragmas",
    ]
    for directory in [build, VENDOR / "sssv/include", VENDOR / "sssv/include/2.0",
                      VENDOR / "sssv/include/2.0/PR", VENDOR / "sssv/include/libc",
                      VENDOR / "MMRecompModTemplate/include"]:
        command += ["-I", str(directory)]
    command += ["-c", str(ROOT / "selector.c"), "-o", str(build / "selector.o")]
    subprocess.run(command, check=True)
    subprocess.run(["ld.lld", str(build / "selector.o"), "-nostdlib", "-T", str(build / "mod.ld"),
                    "--unresolved-symbols=ignore-all", "--emit-relocs", "-e", "0",
                    "--no-nmagic", "--gc-sections", "-Map", str(build / "mod.map"),
                    "-o", str(build / "mod.elf")], check=True)
    environment = dict(os.environ)
    environment["PATH"] = str(ROOT.parent / "tools") + os.pathsep + environment["PATH"]
    subprocess.run([str(ROOT.parent / "tools/RecompModTool"), "mod.toml", "build"],
                   cwd=ROOT, env=environment, check=True)
    print(f"Built {len(hooks)} audited hook targets: {build / 'sssv_any_animal.nrm'}")


if __name__ == "__main__":
    main()
