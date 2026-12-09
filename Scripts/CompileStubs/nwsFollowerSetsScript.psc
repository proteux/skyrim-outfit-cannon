Scriptname nwsFollowerSetsScript extends Quest Hidden

Faction Property nwsFF_storedFac Auto
Faction Property nwsFF_OutTypeFac Auto
Keyword Property nwsFF_homeKey Auto
FormList Property nwsFFHomeChestList Auto
FormList Property nwsFFTownChestList Auto
FormList Property nwsFFOutfitChestList Auto
FormList Property nwsFFOutfitCustomList Auto
FormList Property nwsFFOutfitsCustom Auto
Outfit Property nwsFFBlankOutfit Auto
Form[] Property outfitActors Auto
; Per-slot original ActorBase outfit, saved when NFF first sets up the follower.
; SetOutfit for Home/Town/Normal overwrites ActorBase.defaultOutfit — use this instead.
Form[] Property baseOutfits Auto
