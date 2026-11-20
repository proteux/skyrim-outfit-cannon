# Follow-up research / activities

Items intentionally deferred or that need in-game validation after v0.1.0.

## Stillness and 3D refresh

- Confirm Menu Framework `pauseGame=true` still lets `EquipObject` / NFF `SetOutfit` update meshes; if not, implement the planned brief unpause → equip → re-pause with generation tokens.
- Body refresh trick (unequip/reequip body slot or nude token) if strip leaves a stale mesh — OBody NG 5.3 notes.
- Optional later: OBody-style clone + camera for pose without holding the real NPC (`SetDontMove` remains the v1 hold).

## NFF / NDND

- Validate `OutTypeFac` rank detection from UI (chest kind picker vs actual worn type); consider a Papyrus native that returns the real rank for the Active option.
- Confirm overwrite when NFF-only Save replaces a non-empty chest (add confirm dialog if missing).
- NDND: verify StorageUtil pick keys and `WriteList` with picked-only semantics against installed NDND version.
- Import NFF chest → draft mapping (first FormID per slot) still stubbed in C++; finish via Papyrus helper.

## Catalog

- Race/sex filtering is stubbed (`show all` always). Wire RaceForm / armor addon sex flags when needed.
- Catalog disk cache + load-order hash invalidation not implemented yet (rebuild each session is fine for now).

## Direct assignments

- Re-apply on 3D load / cell attach: hook is only hold-release on load today. Add inventory/3D-load sink to re-equip assignment files.
- MCM “Clear assignment for crosshair target” not wired yet.

## ESP / Mutagen

- Player alias `ForcedReference` to player (0x14) — verify in-game that `oc_PlayerAlias` runs `OnPlayerLoadGame` and crosshair tracking.
- SEQ + light flag on existing saves.

## UX polish

- Update `mock.html` to curated slots 30–43, Save/Cancel footer, no Preview (plan lock).
- Conflict confirm when replacing NFF chest wardrobe.
- Preset delete from UI.
