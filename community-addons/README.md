# Any Animal and JappaWakka HD textures

Two independent add-ons for [Space Station Silicon Valley: Recompiled](https://github.com/Cellenseres/SSSV_Recomp). The packages were built for the official Linux x86-64 v0.2.0 release. Other versions and platforms have not been verified.

## Install

1. Download and unpack the [v0.2.0 port](https://github.com/Cellenseres/SSSV_Recomp/releases/tag/v0.2.0). Run the stock port once and select your own North American US 1.0 ROM. The European ROM and US Rev 1 are incompatible.
2. Close the game. Download either or both packages from [packages](packages/) using GitHub's **Download raw file** button. Keep the original extensions and leave the packages zipped.
3. On Linux, put the packages in `~/.config/SSSVRecompiled/mods/`. If you already use portable mode (`portable.txt` beside the executable), put them in the `mods/` directory beside the executable instead. Create the directory if needed. You can compare the downloads against [SHA256SUMS](packages/SHA256SUMS).
4. Launch the port, open **Mods**, enable the add-ons you want, and start a level. You can disable either add-on from the same menu.

## Any Animal

During a playable level, press **Start** to open the selector. **Up/Down** selects among 62 animals and forms, **Left/Right** changes pages, and **A** transforms. Press **Start** to resume or **B** for the original pause menu. **L** reopens the selector from that pause menu.

Animals can be selected across biomes. Normal hazards still apply, so fish still need water. Racing Hippo uses the regular hippo model while retaining its racing stats and abilities. Keep a backup of your saves when experimenting with transformations.

## JappaWakka HD textures

This optional RT64 conversion includes 189 of 194 replacement images, DDS mipmaps, and 2,169 texture mappings. Unmatched textures and artwork outside the original pack retain their original resolution.

The original pack is by [JappaWakka](https://github.com/JappaWakka/n64-SS_SiliconValley-TexturePack/tree/23dff46fea181e4209b36b21fb2189ed32a9de8a), with contributions credited to AonoZan, sleekdigital, and DMA Design / Rockstar North. The converted texture pack retains [CC BY-NC-SA 4.0](https://creativecommons.org/licenses/by-nc-sa/4.0/). The RTZ includes `CREDITS.md` with original credits and the conversion changes. The packages contain no ROM or save data.

## Rebuild on Linux

You need Python 3.11+, Clang and LLD with MIPS support, a C++ compiler, xxHash development headers and library, Pillow, and PyYAML. From this directory, put your own big-endian US 1.0 ROM at `sssv.n64.us.1.0.z64` (SHA-1 `e5e09205aa743a9e5043a42df72adc379c746b0b`). Get the following repositories at the exact commits in [source-revisions.json](source-revisions.json) and place them in `vendor/` under these names.

| Add-on | Repositories |
| --- | --- |
| Any Animal | `sssv`, `SSSVRecompSyms`, `MMRecompModTemplate` |
| HD textures | `sssv`, `rt64`, `texturepack` |

For the animal selector, place the [Linux RecompModTool](https://github.com/N64Recomp/N64Recomp/releases/tag/mod-tool-release) binary at `tools/RecompModTool` and make it executable. The following commands build the add-ons separately.

```sh
chmod +x tools/RecompModTool
python3 animal-selector/build.py

c++ -std=c++17 -O2 -shared -fPIC -Ivendor/rt64/src \
  tools/texture_hash.cpp -lxxhash -o tools/texture_hash.so
python3 build_texture_pack.py
```

The generated packages are `animal-selector/build/sssv_any_animal.nrm` and `texture-conversion/jappawakka_sssv.rtz`. The latter uses the checked-in match report. `convert_textures.py --scan` regenerates that report for development. The build reads the ROM locally to resolve symbols and texture hashes.

## Troubleshooting

If the game crashes, note the level, selected animal and action, and which add-ons were enabled. Close the game and disable one add-on at a time to narrow down the trigger. On Linux, launch the stock executable from a terminal to save output for a report.

```sh
./SSSVRecompiled > "sssv-$(date +%Y%m%d-%H%M%S).log" 2>&1
```

Include the port version and renderer error when reporting a crash. Keep saves, ROMs and memory dumps local.
