# Outfit Cannon

Outfit Composer for Skyrim Special Edition: browse every playable armor by biped slot, live-preview on any NPC, then **Save** the look.

## Features

- **F1 → Outfit Cannon** (SKSE Menu Framework) — pick a nearby NPC
- Continuous live preview on a **temporary clone at your feet** (free-cam orbit / pan / zoom); the real NPC stays put. Soft-deps RaceMenu/SKEE (+ OBody NG when present) so the clone keeps the NPC's body shape.
- Starts from what they're wearing; **Strip** clears every unlocked slot on the clone (right-click a slot to lock it so Strip leaves it alone)
- **Cancel** drops the clone (real NPC was never changed); **Apply outfit** commits to the real NPC
- **Apply outfit** commits:
  - **NFF follower** (optional): writes the chosen Normal / Town / Home chest and refreshes the outfit. Without NDND the chest holds only the applied outfit, so if anything else is in it you choose whether to move it to your inventory (**Keep a Copy**) or destroy it
  - **NFF + New Day New Duds** (optional): favorites strip for Normal / Town / Home — pick a filled slot or the next Empty; Apply (and Load preset) writes that favorite and sets **today's pick**; right-click a filled slot to delete it; **Random Outfit** (when the strip matches what they're wearing) runs NDND Surprise Me!
  - **House mannequin** (vanilla / HF / DB bases, or any actor with `MannequinActivatorSCRIPT`): writes armor into inventory so ArmorSlots update (survives cell load / re-dress). Detects by base FormID + script, so race-swapping replacers (e.g. Personalized Mannequins) still work. Max **10** pieces; replaced display gear is removed (not dumped to the player). Aiming uses crosshair + activate-trigger linked ref so dummies can be selected.
  - **Otherwise**: direct assignment stored in the save (SKSE co-save), put back on when the NPC loads
- In-memory **clipboard** shared by spells/powers and the UI (**Copy** / **Paste**; optional **Load clipboard** on Apply)
- **My inventory** lists only the armor you're carrying. Items you've favorited are hidden unless you tick **Show favorited**. Pieces picked from it leave your inventory on Apply and go to the NPC, mannequin or NFF chest, keeping their tempering and enchantment. If you have several of a piece, a plain one you aren't wearing goes first, and a favorited one goes last. Replacing the piece or using **Release** gives it back (from an NFF chest, take it out yourself or use **Keep a Copy**)
- **Copy Items** adds a new copy of every piece in the outfit to your inventory
- Three Alteration spells (Self cast — look at target, then cast):
  - Short range: crosshair / mannequin activate-trig resolve
  - Longer range (~192 ft): camera look-cone pick for NPCs and mannequin actors
  - **Outfit Vacuum** — copy their worn outfit into the clipboard
  - **Outfit Cannon** — apply the clipboard outfit to them (no-op if clipboard empty)
  - **Outfit Editor** — open the composer on them
- Presets stored as `plugin` + local FormID (load-order safe)

## Requirements

- Skyrim SE/AE with **SKSE64**
- **Address Library**
- **SKSE Menu Framework**
- **SkyUI** (MCM)
- **PapyrusUtil** (hold cleanup / NDND picks)

Optional:

- **Nether's Follower Framework** — chest apply for stored followers
- **New Day New Duds** — Apply targets a favorite slot and today's worn pick

## Install

Vortex / MO2: install the zip so `OutfitCannon.esp`, `Seq/OutfitCannon.seq`, `SKSE/Plugins/OutfitCannon.dll`, and `Scripts/*.pex` land under Data.

Or from source: `make live` (quit Skyrim first) or `make staging`.

## Caveats

- Preview requires the NPC to share your cell/worldspace (and you must not be mounted). Save still writes the real FormID.
- NFF wears **base-form copies** from the leveled list; tempering/player enchantments on chest items may not show on the worn gear.
- **Strip** clears all biped slots **30–61** except locked ones (right-click a slot). Multi-slot pieces that touch a locked slot are kept.
- The outfit panel’s **Any** card searches the full armor catalog; picking a piece still equips it on the slots its biped mask covers.
- Direct assignments re-apply whenever the NPC loads; they do not edit `ActorBase` outfits. **Release** in the composer forgets one and restores the default outfit.
- Never-nude / underwear mods may re-cover the body after the nude strip — that is expected.

## Build

```bash
# build.local.sh should set VCPKG_ROOT
make test      # DLL + offline tests
make live      # compile Papyrus + ESP + copy to Data, with debug logging
make package   # dist/OutfitCannon-<version>.zip, without debug logging
```

`make package` leaves the PDB out of the zip and saves it as `build/symbols/OutfitCannon-<version>.pdb`. Keep it to read crash logs from that release.

In-game checks are in [`docs/TESTING.md`](docs/TESTING.md).

## Nexus images

The mod page text and images are in `nexus/`. The banners, covers and paper doll were generated with FLUX 3.1 Image. [`nexus/assets/prompts.md`](nexus/assets/prompts.md) has the full prompt, aspect ratio, resolution and request ID for each one.

| Prompt | File |
| --- | --- |
| Banner A | `nexus/assets/banner.jpg` |
| Banner B | `nexus/assets/banner-alt-wardrobe.jpg` |
| Cover A | `nexus/assets/cover.jpg` |
| Cover B | `nexus/assets/cover-alt-square.jpg` |
| Paper doll silhouette | `data/Interface/OutfitCannon/paperdoll.png` |

To regenerate one, run its prompt at the listed aspect ratio and resolution, then save over the file. Results vary between runs, so check that the title text is spelled correctly. The paper doll comes out on solid black: convert the black to transparency before saving, or it will show as a box in the composer.

The other images in `nexus/assets/` are in-game captures.

## License

Copyright (C) 2026 proteux

This program is free software: you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, either version 3 of the License, or (at your option) any later version. It is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See `LICENSE` (`LICENSE.txt` in the release zip) for the full text of the GPL-3.0.

The release zip lists the libraries it includes in `THIRD_PARTY_NOTICES.txt`.
