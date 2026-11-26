# Megapack 0.2.1 HellForge 0.5 Patch

**Fixes CowboyBingus's Vanilla Plus Megapack 0.2.1 on HellForge 0.5, without replacing it.** You keep everything 0.2.1 has, including the full MODS tab and other mods' options.

The Megapack and all its features are CowboyBingus's work (0BSD): https://github.com/CowboyBingus/VanillaPlusMegapack. This is a separate add-on by ALazyNoob. Bingus has stepped away from modding, so this keeps the pack working on 0.5.

## Download
From the [Releases page](https://github.com/alazynoob/megapack-05-patch/releases):
- **No Megapack 0.2.1 yet?** Get `Megapack-0.2.1-HellForge-0.5-bundle.zip`, unzip it, add BOTH zips inside to HellForge.
- **Already have the original 0.2.1?** Just add `megapack-05-patch-0.1.0.1.zip`.

The bundle mirrors CowboyBingus's original Vanilla Plus Megapack 0.2.1 unchanged, because its original download is gone. It is licensed 0BSD, which allows redistribution, and all credit goes to CowboyBingus. DLL SHA-256: `420d881fd496acbc6fa630b9d8af6b3e8ee1bc2d5f2c9ee7fab0066892024e1b`.

## What it fixes
On HellForge 0.5 these features fail with "Unsupported avatar resource" or "not an avatar entity", or silently do nothing:
- Match Your Colors
- Shallow Water Diving
- Consistent Vaulting
- Controllable Hover Pack
- Holster Your Shield
- Ship Station Hotkeys
- Reinforcement Beacons

**Cause:** the pack looks up your Helldiver at a fixed memory address, and HellForge 0.5 moves that data. When the game loads, this add-on asks the game where the data really is and corrects those 12 places in the pack. It checks every byte first. If anything doesn't match exactly (a different Megapack version, a different game build), it changes nothing and writes one line to its log saying why.

## Install
1. Use the **original Vanilla Plus Megapack 0.2.1**. Remove any other version or patched copy, including our earlier 0.1.0.1 build: only one Megapack may be installed.
2. Add `megapack-05-patch-0.1.0.1.zip` (below) in HellForge and switch it on. Keep the Megapack on.
3. Optional check: `logs\sessions\<newest>\mod-alazynoob.megapack-05-patch.log` should say `patched 12 sites`.

## Tested (HellForge 0.5, solo, original 0.2.1)
Working: Match Your Colors (colors and settings), the MODS tab with all mods listed, Holster Your Shield, vaulting, shallow diving, Hover Pack steering, the F1 ship hotkey.

## Not tested yet
- Co-op. Each player's game patches its own copy; players without this add-on can still join.
- Reinforcement Beacons.

## Known issue
F5 and F8 clash with HellForge's own keys (F8 opens the editor). Rebind them in the Mod Bindings menu.

Source: `src/`. License: 0BSD (see LICENSE).
