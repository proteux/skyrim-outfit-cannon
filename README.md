# Outfit Cannon

Outfit Composer for Skyrim Special Edition: browse every playable armor by biped slot, live-preview on any NPC, then **Save** the look.

## Features

- **F1 → Outfit Cannon** (SKSE Menu Framework) — pick a nearby NPC
- Continuous live preview on a **temporary clone at your feet** (free-cam orbit / pan / zoom); the real NPC stays put. Soft-deps RaceMenu/SKEE (+ OBody NG when present) so the clone keeps the NPC's body shape.
- Starts from what they're wearing; **Strip** clears every unlocked slot on the clone (right-click a slot to lock it so Strip leaves it alone)
- **Cancel** drops the clone (real NPC was never changed); **Apply outfit** commits to the real NPC
- **Apply outfit** commits:
  - **NFF follower** (optional): writes the chosen Normal / Town / Home chest and refreshes the outfit
  - **NFF + New Day New Duds** (optional): favorites strip for Normal / Town / Home — pick a filled slot or the next Empty; Apply (and Load preset) writes that favorite and sets **today's pick**; **Random Outfit** (when the strip matches what they're wearing) runs NDND Surprise Me!
  - **House mannequin** (vanilla / HF / DB bases, or any actor with `MannequinActivatorSCRIPT`): writes armor into inventory so ArmorSlots update (survives cell load / re-dress). Detects by base FormID + script, so race-swapping replacers (e.g. Personalized Mannequins) still work. Max **10** pieces; replaced display gear is removed (not dumped to the player). Aiming uses crosshair + activate-trigger linked ref so dummies can be selected.
  - **Otherwise**: direct assignment stored in the save (SKSE co-save), put back on when the NPC loads
- In-memory **clipboard** shared by spells/powers and the UI (**Copy** / **Paste**; optional **Load clipboard** on Apply)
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
make live      # compile Papyrus + ESP + copy to Data
make package   # dist/OutfitCannon-<version>.zip
```

## License

Personal / as released on Nexus. See repository for details.
