# Nexus release checklist

Paste into the Nexus Mods upload form for Skyrim Special Edition.

## Update the changelog

Add a `Version:` section for the new `VERSION` at the top of `CHANGELOG.txt`, with `New:`, `Change:` and `Fix:` lines written for players.

## Build the archive

```
make package    # builds, tests, writes dist/OutfitCannon-<version>.zip
```

Confirm the zip has `OutfitCannon.esp`, `Seq/OutfitCannon.seq`, `SKSE/Plugins/OutfitCannon.dll`, and `Scripts/*.pex`. `make package` stops if a file is missing or unexpected, or if debug logging is on. The PDB is saved to `build/symbols/`, not the zip.

## Mod details

| Field | Value |
| --- | --- |
| Game | Skyrim Special Edition |
| Name | Outfit Cannon |
| Author | proteux |
| Version | Same as `VERSION` |
| Category | User Interface / Utilities |
| Adult content | No |
| Language | English |

**Brief overview** (350 characters max): paste `nexus/summary.txt`.

**Detailed description:** paste `nexus/description.bbcode`. Use the Nexus BBCode toggle (`[ ]`) before pasting.

**Tags:** User Interface, SKSE, Clothing, Armor, Utilities, Followers.

## Requirements tab

| Mod | Notes |
| --- | --- |
| [Address Library for SKSE Plugins](https://www.nexusmods.com/skyrimspecialedition/mods/32444) | |
| [SKSE Menu Framework](https://www.nexusmods.com/skyrimspecialedition/mods/120352) | Hosts the composer |
| [SkyUI](https://www.nexusmods.com/skyrimspecialedition/mods/12604) | MCM |
| [PapyrusUtil SE](https://www.nexusmods.com/skyrimspecialedition/mods/13048) | Hold cleanup / NDND picks |

Off-site:

| Name | URL |
| --- | --- |
| SKSE64 | https://skse.silverlock.org/ |

Optional (soft deps — do not hard-require):

| Mod | Notes |
| --- | --- |
| [Nether's Follower Framework](https://www.nexusmods.com/skyrimspecialedition/mods/55653) | Chest apply |
| [New Day New Duds](https://www.nexusmods.com/skyrimspecialedition/mods/195884) | Favorite strip + today's pick |

## Files tab

| Field | Value |
| --- | --- |
| File | `dist/OutfitCannon-<version>.zip` |
| File name | Outfit Cannon |
| Category | Main Files |
| Version | Same as `VERSION` |

**File description:**

> SKSE plugin + ESP. Install with Vortex/MO2 into Data. Built for Skyrim SE/AE 1.6.1170 and 1.5.97.

**Changelog:** paste the lines for every version since the last upload from `CHANGELOG.txt`.

## Images

| Role | File | Notes |
| --- | --- | --- |
| Header banner | `nexus/assets/banner.jpg` (3136×1344) | Manage → Images → header |
| Primary / cover | `nexus/assets/cover.jpg` (1920×1080) | Upload first; set as primary thumbnail |
| Alternates | `banner-alt-wardrobe.jpg`, `cover-alt-square.jpg` | Swap in if you prefer |

Then add in-game screenshots (1920×1080+):

1. Composer open with clone preview and free-cam
2. Biped slot browser / armor catalog
3. Normal / Town / Home strip with NDND favorites (if those mods are installed)
4. House mannequin after Apply
5. Spell book showing Vacuum / Cannon / Editor

## Permissions (GPL-3.0 via CommonLibSSE-NG)

The zip includes the licence, third-party notices and README. Link the public GitHub repo on the mod page.

- Upload to other sites: Yes
- Modify and release: Yes, under GPL-3.0
- Credit: required
- Source code: https://github.com/proteux/skyrim-outfit-cannon

## After publishing

- Put the Nexus mod ID into any Vortex `meta.ini` / `modid=` slot if you use staging builds.
- Tag the commit: `git tag v<version> && git push --tags`.
