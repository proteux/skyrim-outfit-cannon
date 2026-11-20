Scriptname oc_MainQuest extends Quest

string Property MOD_VERSION = "0.1.24" Auto
string Property LOG_NAME = "OutfitCannon" Auto
bool Property Active = true Auto

Actor Property LastWatched Auto

int Property OUTFIT_NORMAL = 0 AutoReadOnly
int Property OUTFIT_TOWN = 1 AutoReadOnly
int Property OUTFIT_HOME = 2 AutoReadOnly
int Property MAX_LIST = 255 AutoReadOnly

Function Startup()
	MOD_VERSION = "0.1.24"
	Log("startup " + MOD_VERSION)
	RegisterForCrosshairRef()
	Actor player = Game.GetPlayer()
	if player
		if OpenPower && !player.HasSpell(OpenPower)
			player.AddSpell(OpenPower, false)
		endif
		if VacuumPower && !player.HasSpell(VacuumPower)
			player.AddSpell(VacuumPower, false)
		endif
		if CannonPower && !player.HasSpell(CannonPower)
			player.AddSpell(CannonPower, false)
		endif
	endif
EndFunction

Event OnCrosshairRefChange(ObjectReference ref)
	Actor a = ref as Actor
	if a
		LastWatched = a
	endif
EndEvent

Spell Property OpenPower Auto
Spell Property VacuumPower Auto
Spell Property CannonPower Auto

Function Log(string text)
	string line = MOD_VERSION + " " + text
	if !Debug.TraceUser(LOG_NAME, line, 0)
		Debug.OpenUserLog(LOG_NAME)
		Debug.TraceUser(LOG_NAME, line, 0)
	endif
EndFunction

Function Note(string text)
	Debug.Notification(text)
	Log(text)
EndFunction

; Called from DLL after SetPendingPieces. Returns "ok:…" or an error string.
string Function SaveOutfitFromDll(Actor akTarget, int aiKind)
	if !Active
		OutfitCannon.ClearPendingPieces()
		return "Outfit Cannon is inactive"
	endif
	if !akTarget
		OutfitCannon.ClearPendingPieces()
		return "No target"
	endif
	Form[] pieces = Utility.CreateFormArray(OutfitCannon.GetPendingPieceCount())
	int n = 0
	int i = 0
	int count = OutfitCannon.GetPendingPieceCount()
	while i < count
		Form f = OutfitCannon.GetPendingPiece(i)
		if f && IndexOf(pieces, n, f) < 0
			pieces[n] = f
			n += 1
		endif
		i += 1
	endwhile
	OutfitCannon.ClearPendingPieces()
	if n <= 0
		; Allow empty outfit save (strip).
	endif
	if n > MAX_LIST
		return "Too many pieces (max 255)"
	endif

	nwsFollowerSetsScript sets = GetSets()
	if sets && IsNffEligible(akTarget, sets)
		return SaveNff(akTarget, aiKind, pieces, n, sets)
	endif
	; Direct path is handled in the DLL; Papyrus only needed for NFF.
	return "ok:direct-skip"
EndFunction

bool Function IsNffEligible(Actor akTarget, nwsFollowerSetsScript sets)
	if !akTarget || !sets || !akTarget.IsInFaction(sets.nwsFF_storedFac)
		return false
	endif
	int rank = akTarget.GetFactionRank(sets.nwsFF_OutTypeFac)
	return rank >= OUTFIT_NORMAL && rank <= OUTFIT_HOME
EndFunction

nwsFollowerSetsScript Function GetSets()
	return Game.GetFormFromFile(0x000487C1, "nwsFollowerFramework.esp") as nwsFollowerSetsScript
EndFunction

int Function FollowerSlot(Actor akTarget, nwsFollowerSetsScript sets)
	if !akTarget.IsInFaction(sets.nwsFF_storedFac)
		return -1
	endif
	return akTarget.GetFactionRank(sets.nwsFF_storedFac)
EndFunction

ObjectReference Function ChestFor(Actor akTarget, int kind, nwsFollowerSetsScript sets)
	int slot = FollowerSlot(akTarget, sets)
	if slot < 0
		return None
	endif
	FormList chests = None
	if kind == OUTFIT_HOME
		chests = sets.nwsFFHomeChestList
	elseif kind == OUTFIT_TOWN
		chests = sets.nwsFFTownChestList
	else
		chests = sets.nwsFFOutfitChestList
	endif
	if !chests
		return None
	endif
	return chests.GetAt(slot) as ObjectReference
EndFunction

LeveledItem Function CustomList(Actor akTarget, nwsFollowerSetsScript sets)
	int slot = FollowerSlot(akTarget, sets)
	if slot < 0
		return None
	endif
	return sets.nwsFFOutfitCustomList.GetAt(slot) as LeveledItem
EndFunction

Outfit Function CustomOutfit(Actor akTarget, nwsFollowerSetsScript sets)
	int slot = FollowerSlot(akTarget, sets)
	if slot < 0
		return None
	endif
	return sets.nwsFFOutfitsCustom.GetAt(slot) as Outfit
EndFunction

string Function PickKey(int kind)
	if kind == OUTFIT_HOME
		return "ndnd_home_pick"
	elseif kind == OUTFIT_TOWN
		return "ndnd_town_pick"
	endif
	return "ndnd_normal_pick"
EndFunction

bool Function NdndPresent()
	return Game.GetFormFromFile(0x800, "NewDayNewDuds.esp")
EndFunction

string Function SaveNff(Actor akTarget, int kind, Form[] pieces, int count, nwsFollowerSetsScript sets)
	ObjectReference chest = ChestFor(akTarget, kind, sets)
	LeveledItem list = CustomList(akTarget, sets)
	Outfit custom = CustomOutfit(akTarget, sets)
	if !chest || !list || !custom || !sets.nwsFFBlankOutfit
		return "NFF outfit records missing"
	endif

	bool ndnd = NdndPresent()
	if ndnd
		; Ensure draft pieces are in the chest; keep wardrobe pool.
		int i = 0
		while i < count
			if pieces[i] && chest.GetItemCount(pieces[i]) <= 0
				chest.AddItem(pieces[i], 1, true)
			endif
			i += 1
		endwhile
		string key = PickKey(kind)
		StorageUtil.FormListClear(akTarget, key)
		i = 0
		while i < count
			if pieces[i]
				StorageUtil.FormListAdd(akTarget, key, pieces[i], false)
			endif
			i += 1
		endwhile
		int written = WriteListPicked(akTarget, list, custom, sets, pieces, count)
		if written < 0
			return "Could not write NFF list"
		endif
		Note("Saved " + count + " pieces to NFF+" + KindName(kind) + " (NDND today)")
		return "ok:nff+ndnd"
	endif

	; NFF only: replace chest contents with draft.
	chest.RemoveAllItems()
	int j = 0
	while j < count
		if pieces[j]
			chest.AddItem(pieces[j], 1, true)
		endif
		j += 1
	endwhile
	int w = WriteListFull(akTarget, list, custom, sets, pieces, count)
	if w < 0
		return "Could not write NFF list"
	endif
	Note("Saved " + count + " pieces to NFF " + KindName(kind))
	return "ok:nff"
EndFunction

string Function KindName(int kind)
	if kind == OUTFIT_HOME
		return "Home"
	elseif kind == OUTFIT_TOWN
		return "Town"
	endif
	return "Normal"
EndFunction

int Function WriteListFull(Actor akTarget, LeveledItem list, Outfit custom, nwsFollowerSetsScript sets, Form[] pieces, int count)
	return WriteList(akTarget, list, custom, sets, pieces, count, false)
EndFunction

int Function WriteListPicked(Actor akTarget, LeveledItem list, Outfit custom, nwsFollowerSetsScript sets, Form[] pieces, int count)
	return WriteList(akTarget, list, custom, sets, pieces, count, true)
EndFunction

int Function WriteList(Actor akTarget, LeveledItem list, Outfit custom, nwsFollowerSetsScript sets, Form[] pieces, int count, bool abPickedOnly)
	if akTarget.IsInCombat() || akTarget.IsBleedingOut()
		return 0
	endif
	list.Revert()
	int i = 0
	while i < count
		if pieces[i]
			list.AddForm(pieces[i], 1, 1)
		endif
		i += 1
	endwhile
	bool loaded = akTarget.Is3DLoaded()
	if loaded
		akTarget.SetOutfit(sets.nwsFFBlankOutfit, false)
		Utility.WaitMenuMode(0.3)
	endif
	akTarget.SetOutfit(custom, false)
	if loaded
		Utility.WaitMenuMode(0.1)
	endif
	return 1
EndFunction

int Function IndexOf(Form[] pool, int count, Form item)
	int i = 0
	while i < count
		if pool[i] == item
			return i
		endif
		i += 1
	endwhile
	return -1
EndFunction
