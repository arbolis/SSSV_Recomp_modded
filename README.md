# Space Station Silicon Valley: Recompiled — Any Animal & HD Textures

Press **Start** during a level to choose from **62 animals and forms**, including animals from other biomes. You can also install an optional RT64 conversion of JappaWakka’s HD texture pack. The two add-ons can be enabled independently in the stock PC port.

The packages were verified with the **Linux x86-64 v0.2.0 release** of Space Station Silicon Valley: Recompiled. Bring your own **North American (US) 1.0 ROM**. The European ROM and US Rev 1 are incompatible. The downloads contain the add-ons only.

## Install

1. Download and unpack [upstream v0.2.0](https://github.com/Cellenseres/SSSV_Recomp/releases/tag/v0.2.0). Run the port once, select your US 1.0 ROM, then close the game.
2. Download [Any Animal](community-addons/packages/sssv_any_animal.nrm?raw=1), [JappaWakka HD Textures](community-addons/packages/jappawakka_sssv.rtz?raw=1), or both. Keep the `.nrm` and `.rtz` files intact. [SHA-256 checksums](community-addons/packages/SHA256SUMS)
3. Put the files in `~/.config/SSSVRecompiled/mods/` on Linux. If you already use portable mode (`portable.txt` beside the executable), put them in the `mods/` directory beside the executable. Create the directory if needed.
4. Launch the port, open **Mods**, enable the add-ons you want, and start a level. You can disable either add-on from the same menu.

## Use Any Animal

| Input | Action |
| --- | --- |
| **Start** during a level | Open the animal selector |
| **Up / Down** | Move through the list |
| **Left / Right** | Change pages |
| **A** | Transform into the selected animal |
| **Start** in the selector | Resume play |
| **B** in the selector | Open the original pause menu |
| **L** in the original pause menu | Reopen the animal selector |

Normal hazards still apply, so fish still need water. Racing Hippo uses the regular hippo model and keeps its racing stats and abilities. Every animal’s actions have yet to be tested in every level.

## What the texture pack changes

The RT64 conversion covers 189 of the original pack’s 194 replacement images and adds DDS mipmaps. Textures outside that coverage retain their original resolution. The conversion retains the original pack’s [CC BY-NC-SA 4.0 license](https://creativecommons.org/licenses/by-nc-sa/4.0/). The RTZ includes credits and a description of the conversion changes. [Original pack by JappaWakka](https://github.com/JappaWakka/n64-SS_SiliconValley-TexturePack/tree/23dff46fea181e4209b36b21fb2189ed32a9de8a)

## Troubleshooting and source

If you hit a crash, disable one add-on at a time to see when it occurs. For a report, note the level, selected animal, action, and enabled add-ons. The [build and troubleshooting guide](community-addons/README.md) includes source revisions, rebuild commands, and how to capture a log.

This fork builds on [Space Station Silicon Valley: Recompiled by Cellenseres and contributors](https://github.com/Cellenseres/SSSV_Recomp). See the [upstream README](https://github.com/Cellenseres/SSSV_Recomp/blob/a4dbfe40e205bd804c76db62227e94f6d5858a9b/README.md) for the base port’s features and system requirements.
