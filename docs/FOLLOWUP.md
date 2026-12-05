# Follow-up research / activities

Items intentionally deferred or that need in-game validation after v0.1.0.

## Stillness and 3D refresh

- Composer window runs with `pauseGame=false` (clone AI off). Revisit only if world motion during edit is a problem.
- Body refresh trick (unequip/reequip body slot or nude token) if strip leaves a stale mesh — OBody NG 5.3 notes.
- Done: clone-at-player + free-cam orbit/pan/zoom (`PreviewStage`). Real NPC is not held/`SetDontMove`'d during clone edit.
- Done: preview clone body sync via soft-dep SKEE BodyMorph + OBody NG (`BodySync`) — copies morphs at spawn/3D-ready and re-syncs if OBody regenerates the temp FormID.

## NFF / NDND

- Validate `OutTypeFac` rank detection from UI (chest kind picker vs actual worn type); consider a Papyrus native that returns the real rank for the Active option.
- Confirm overwrite when NFF-only Save replaces a non-empty chest (add confirm dialog if missing).
- NDND favorite strip writes `ndnd_*_fav_N` + pick; re-verify against installed NDND after MCM Max favorites changes mid-session.
- Import NFF chest → draft mapping (first FormID per slot) still stubbed in C++; favorite→draft import is wired.

## Catalog

- Race/sex filtering is stubbed (`show all` always). Wire RaceForm / armor addon sex flags when needed.
- Catalog disk cache + load-order hash invalidation not implemented yet (rebuild each session is fine for now).

## Direct assignments

- Re-apply on 3D load / cell attach: hook is only hold-release on load today. Add inventory/3D-load sink to re-equip assignment files.
- MCM “Clear assignment for crosshair target” not wired yet.

## Mannequins

- Done: Apply via Papyrus AddItem/Unequip so ArmorSlot* persists across EquipCurrentArmor.
- Done: detect by actor base FormID + `MannequinActivatorSCRIPT` cast (not race — race-swapping replacers).
- Done: aim resolve via crosshair + activate children / nearest mannequin base (trig has no Linked Ref).
- Done: replaced mannequin armor is destroyed, not given to the player.
- Done: clear ArmorSlot01–10 before refill (USSEP duplicate/full bounce was dumping copies into the player inventory; only empty slots were equipping).
- Done: do not call EquipCurrentArmor after scripted dress on Hylios — its UnequipAll clears ArmorSlots via OnObjectUnequipped (flash then nude). Use ClearArmorSlots + AddItem + deferred EquipItem(preventRemoval).
- Done: Self spells + camera look-cone pick for distant NPCs/mannequin actors (TargetActor broke activate-trig mannequins).
- Optional: surface a clearer UI hint when draft piece count exceeds 10.
- Optional: LOS ray so look-pick cannot select through walls.

## ESP / Mutagen

- Player alias `ForcedReference` to player (0x14) — verify in-game that `oc_PlayerAlias` runs `OnPlayerLoadGame` and crosshair tracking.
- SEQ + light flag on existing saves.

## UX polish

- Update `mock.html` to curated slots 30–43, Save/Cancel footer, no Preview (plan lock).
- Conflict confirm when replacing NFF chest wardrobe.
- Preset delete from UI.
