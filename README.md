# Megapack 0.2.1 HellForge 0.5 Patch

**Fixes CowboyBingus's Vanilla Plus Megapack 0.2.1 on HellForge 0.5, without replacing it.** You keep everything 0.2.1 has, including the full MODS tab and other mods' options.

The Megapack and all its features are CowboyBingus's work (0BSD): https://github.com/CowboyBingus/VanillaPlusMegapack. This is a separate add-on by ALazyNoob. Bingus has stepped away from modding, so this keeps the pack working on 0.5.

## Download
From the [Releases page](https://github.com/alazynoob/megapack-05-patch/releases):
- `megapack-05-patch-0.1.0.2.zip`: the patch.
- `Vanilla-Plus-Megapack-0.2.1-original.zip`: CowboyBingus's original Megapack 0.2.1, mirrored unchanged because its original download is gone (only needed if you don't have 0.2.1). Licensed 0BSD, which allows redistribution; all credit to CowboyBingus.
- `Vanilla-Plus-Megapack-0.2.1-original.zip.sha256`: its SHA-256.

Install both zips in HellForge and switch both on.

## What it fixes
On HellForge 0.5 these features fail with "Unsupported avatar resource" or "not an avatar entity", or silently do nothing:
- Match Your Colors
- Shallow Water Diving
- Consistent Vaulting
- Controllable Hover Pack
- Holster Your Shield
- Ship Station Hotkeys
- Reinforcement Beacons
- Sticky Grenade Handles (new in 0.1.0.2): the handles of the G-123 Thermite and the G-109 Urchin sticky stun grenade bounce instead of sticking.

**Cause:** the pack looks up your Helldiver at a fixed memory address, and HellForge 0.5 moves that data. When the game loads, this add-on asks the game where the data really is and corrects those 12 places in the pack. It checks every byte first. If anything doesn't match exactly (a different Megapack version, a different game build), it changes nothing and writes one line to its log saying why.

**Sticky Grenade Handles:** the pack's own change edits a material the handle no longer uses on this game version. At each mission start, spawn and grenade throw, this add-on points each grenade's handle at the same sticky material as its head, after checking every value it reads. Again, if anything doesn't match, it changes nothing and logs why.

## Install
1. Use the **original Vanilla Plus Megapack 0.2.1**. Remove any other version or patched copy, including our withdrawn vanilla-plus-megapack-0.1.0.1-hf05 build: only one Megapack may be installed.
2. Add `megapack-05-patch-0.1.0.2.zip` (below) in HellForge and switch it on. Keep the Megapack on.
3. Reinforcement Beacons, Better Stratagem Bounce and Hellpod Steering Unlocked: the Megapack switches these off while HellForge's own Vanilla Plus is on. Switch HellForge's Vanilla Plus off if you want the Megapack's versions.
4. Optional check: `logs\sessions\<newest>\mod-alazynoob.megapack-05-patch.log` should say `patched 12 sites`, and `sticky handle: ... -> material 26` in a mission where you carry a Thermite or Urchin.

## Tested (HellForge 0.5, original 0.2.1)
Working: Match Your Colors (colors and settings), the MODS tab with all mods listed, Holster Your Shield, vaulting, shallow diving, Hover Pack steering, the F1 ship hotkey, Reinforcement Beacons (respawn at your death position, solo). 0.1.0.2: Thermite and Urchin handles stick (first throw of the mission, after a respawn, 10/10 handle-first), solo and in a two-player game.

## Co-op
- Tested with two players. Each player's game patches its own copy, so each player needs this add-on for their own features and grenade handles.

## Known issues
- F5 and F8 clash with HellForge's own keys (F8 opens the editor). Rebind them in the Mod Bindings menu.
- Other Megapack builds going around (0.1.1, 0.2.3 and others) are not CowboyBingus's and are not supported; with them this patch changes nothing.

Source: `src/`. License: 0BSD (see LICENSE).
