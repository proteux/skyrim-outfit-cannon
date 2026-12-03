Scriptname Actor extends ObjectReference Hidden

int Function GetFactionRank(Faction akFaction) native

Function SetFactionRank(Faction akFaction, int aiRank) native

bool Function IsInFaction(Faction akFaction) native

Function AddToFaction(Faction akFaction) native

Function RemoveFromFaction(Faction akFaction) native

bool Function IsInCombat() native

bool Function IsDead() native

bool Function IsBleedingOut() native

bool Function RemoveSpell(Spell akSpell) native

Function SetOutfit(Outfit akOutfit, bool abSleepOutfit = false) native

bool Function IsEquipped(Form akItem) native

bool Function AddSpell(Spell akSpell, bool abVerbose = true) native

bool Function HasSpell(Form akForm) native

Race Function GetRace() native

ActorBase Function GetActorBase()
	return GetBaseObject() as ActorBase
EndFunction

Function EquipItem(Form akItem, bool abPreventRemoval = false, bool abSilent = false) native

Function UnequipItem(Form akItem, bool abPreventEquip = false, bool abSilent = false) native
