Scriptname oc_MainQuest extends Quest

string Property MOD_VERSION = "0.4.15" Auto
string Property LOG_NAME = "OutfitCannon" Auto
bool Property Active = true Auto

Actor Property LastWatched Auto

int Property OUTFIT_NORMAL = 0 AutoReadOnly
int Property OUTFIT_TOWN = 1 AutoReadOnly
int Property OUTFIT_HOME = 2 AutoReadOnly
int Property MAX_LIST = 255 AutoReadOnly
; Vanilla MannequinActivatorSCRIPT ArmorSlot01-10 capacity.
int Property MAX_MANNEQUIN = 10 AutoReadOnly
; Search radius from MannequinActivateTrig / aim ref to the mannequin actor.
; Other items in the NFF chest when saving over it. Same values as ChestItems in the DLL.
int Property OTHERS_ASK = 0 AutoReadOnly
int Property OTHERS_KEEP = 1 AutoReadOnly
int Property OTHERS_DESTROY = 2 AutoReadOnly
float Property MANNEQUIN_AIM_RADIUS = 512.0 AutoReadOnly
; Camera look-cone fallback for Self spells (~192 ft). Past engine crosshair pick range.
float Property LOOK_PICK_DISTANCE = 4096.0 AutoReadOnly

Function Startup()
	MOD_VERSION = "0.4.15"
	OutfitCannon.SetReapplyEnabled(Active)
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
	; Prefer what's under the reticle; clear when looking at nothing so stale NPCs don't stick.
	LastWatched = ActorFromAimRef(ref)
EndEvent

; Crosshair → Actor. Vanilla MannequinActivateTrig has NO linked ref to the mannequin
; (mannequin's Activate Parent is the trigger; mannequin Linked Ref is the pose marker).
; Fall back to closest known mannequin base near the aim ref.
Actor Function ActorFromAimRef(ObjectReference ref)
	if !ref
		return None
	endif
	Actor a = ref as Actor
	if a
		return a
	endif
	ObjectReference linked = ref.GetLinkedRef()
	if linked
		a = linked as Actor
		if a
			return a
		endif
		; Pose marker often links back to the mannequin.
		a = linked.GetLinkedRef() as Actor
		if a
			return a
		endif
	endif
	; DLL scans ProcessLists for MannequinActivatorSCRIPT / Manakin / known bases.
	; Needed for Hylios trigs that are named "Mannequin" but are not Actors.
	a = OutfitCannon.FindNearbyMannequin(ref, MANNEQUIN_AIM_RADIUS)
	if a
		return a
	endif
	return ClosestMannequinNear(ref)
EndFunction

Actor Function ClosestMannequinNear(ObjectReference akCenter)
	if !akCenter
		return None
	endif
	Actor best = None
	best = PickCloserMannequin(best, akCenter, FindMannequinBase(akCenter, 0x00089A85, "Skyrim.esm"))
	best = PickCloserMannequin(best, akCenter, FindMannequinBase(akCenter, 0x00015D5D, "HearthFires.esm"))
	best = PickCloserMannequin(best, akCenter, FindMannequinBase(akCenter, 0x00008B32, "HearthFires.esm"))
	best = PickCloserMannequin(best, akCenter, FindMannequinBase(akCenter, 0x0002A378, "Dragonborn.esm"))
	best = PickCloserMannequin(best, akCenter, FindMannequinBase(akCenter, 0x0002A379, "Dragonborn.esm"))
	best = PickCloserMannequin(best, akCenter, FindMannequinBase(akCenter, 0x0002A37A, "Dragonborn.esm"))
	; Hylios Female Mannequins — extra ESL actor bases (plugin may be absent).
	int hid = 0x800
	while hid <= 0x807
		best = PickCloserMannequin(best, akCenter, FindMannequinBase(akCenter, hid, "HyliosFemaleMannequins.esp"))
		hid += 1
	endwhile
	return best
EndFunction

Actor Function FindMannequinBase(ObjectReference akCenter, int aiLocalId, string asPlugin)
	ActorBase base = Game.GetFormFromFile(aiLocalId, asPlugin) as ActorBase
	if !base
		return None
	endif
	return Game.FindClosestReferenceOfTypeFromRef(base, akCenter, MANNEQUIN_AIM_RADIUS) as Actor
EndFunction

Actor Function PickCloserMannequin(Actor akBest, ObjectReference akCenter, Actor akCand)
	if !akCand || !akCenter
		return akBest
	endif
	float d = akCenter.GetDistance(akCand)
	if d > MANNEQUIN_AIM_RADIUS
		return akBest
	endif
	if !akBest
		return akCand
	endif
	if d < akCenter.GetDistance(akBest)
		return akCand
	endif
	return akBest
EndFunction

; Crosshair / mannequin-trig first, then camera look-cone (long range), then last watched.
; akSpellTarget is ignored for Self spells (it's the player).
Actor Function ResolveAimActor(Actor akSpellTarget = None)
	ObjectReference cross = Game.GetCurrentCrosshairRef()
	Actor a = ActorFromAimRef(cross)
	string via = "miss"
	if a
		via = "crosshair"
	elseif akSpellTarget && akSpellTarget != Game.GetPlayer()
		a = akSpellTarget
		via = "spell"
	else
		a = OutfitCannon.LookPickActor(LOOK_PICK_DISTANCE)
		if a
			via = "look"
		elseif LastWatched
			a = LastWatched
			via = "last"
		endif
	endif
	; Aiming at an animal is a miss � never fall through to someone else nearby.
	Actor picked = a
	if a && !OutfitCannon.CanWearOutfit(a)
		a = None
		via += " rejected"
	endif
	; Don't call functions on the NPC here: if other scripts have them jammed, the call never returns.
	OutfitCannon.LogAim(via, cross, picked)
	return a
EndFunction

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
; aiFavIndex: -2 = today's pick only (no favorite write), -1 = append next empty, >=0 = overwrite that favorite.
; Returns "confirm:<count>" and changes nothing when the NFF chest has other items in it and aiOthers is
; OTHERS_ASK. Ask the player, then call again with OTHERS_KEEP (moves them to the player) or OTHERS_DESTROY.
; abWearNow: dress an NFF follower even if aiKind isn't the kind they're wearing. When false, that case only
; updates the chest (and NDND data) and returns "ok:stored"; NFF puts it on at its next switch to aiKind.
string Function SaveOutfitFromDll(Actor akTarget, int aiKind, int aiFavIndex = -2, int aiOthers = 0, bool abWearNow = true)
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
	if n > MAX_LIST
		return "Too many pieces (max 255)"
	endif

	nwsFollowerSetsScript sets = GetSets()
	if sets && IsNffEligible(akTarget, sets)
		return SaveNff(akTarget, aiKind, pieces, n, sets, aiFavIndex, aiOthers, abWearNow)
	endif
	if IsHouseMannequin(akTarget)
		return SaveMannequin(akTarget, pieces, n)
	endif
	; Direct path is handled in the DLL; Papyrus only needed for NFF / mannequins.
	return "ok:direct-skip"
EndFunction

; Worn NFF outfit kind (0/1/2) or -1 if ineligible. Real follower only — never a preview clone.
int Function GetWornOutfitKind(Actor akTarget)
	nwsFollowerSetsScript sets = GetSets()
	if !sets || !IsNffEligible(akTarget, sets)
		return -1
	endif
	return akTarget.GetFactionRank(sets.nwsFF_OutTypeFac)
EndFunction

; Fills OutfitCannon fav-query natives for the DLL UI. Returns "ok:…" or an error.
; Always reads StorageUtil on the real actor (preview clones have empty NDND keys).
string Function QueryFavoritesFromDll(Actor akTarget, int aiKind)
	OutfitCannon.ReportFavMeta(0, 6)
	OutfitCannon.ReportFavKindCount(0, 0)
	OutfitCannon.ReportFavKindCount(1, 0)
	OutfitCannon.ReportFavKindCount(2, 0)
	OutfitCannon.ReportWornKind(-1)
	if !akTarget
		return "No target"
	endif
	if !NdndPresent()
		return "ok:no-ndnd"
	endif

	; Clones are remapped in the DLL (RealFollowerOrNull). Do not use formId < 0 here —
	; light/ESL (0xFE) FormIDs are negative as signed ints and would refuse real followers.

	; Favorites are NFF-follower-only — never surface NDND slots for random NPCs.
	nwsFollowerSetsScript sets = GetSets()
	if !sets || !IsNffEligible(akTarget, sets)
		return "ok:not-follower"
	endif

	; Worn category for Random Outfit visibility (OutTypeFac rank).
	int worn = akTarget.GetFactionRank(sets.nwsFF_OutTypeFac)
	if worn >= OUTFIT_NORMAL && worn <= OUTFIT_HOME
		OutfitCannon.ReportWornKind(worn)
	endif

	int cap = NdndMaxFavorites()
	int filled = 0
	int k = 0
	while k <= OUTFIT_HOME
		int n = StorageUtil.GetIntValue(akTarget, FavCountKey(k), 0)
		if n < 0
			n = 0
		endif
		if n > cap
			n = cap
		endif
		OutfitCannon.ReportFavKindCount(k, n)
		OutfitCannon.ReportKindRandomized(k, NdndManages(k))
		if k == aiKind
			filled = n
		endif
		k += 1
	endwhile

	OutfitCannon.ReportFavMeta(filled, cap)
	; Re-apply kind counts after ReportFavMeta (it clears pieceCounts only now).
	k = 0
	while k <= OUTFIT_HOME
		int n = StorageUtil.GetIntValue(akTarget, FavCountKey(k), 0)
		if n < 0
			n = 0
		endif
		if n > cap
			n = cap
		endif
		OutfitCannon.ReportFavKindCount(k, n)
		k += 1
	endwhile
	int i = 0
	while i < filled
		OutfitCannon.ReportFavPieceCount(i, StorageUtil.FormListCount(akTarget, FavKey(aiKind, i)))
		i += 1
	endwhile
	return "ok"
EndFunction

; Loads favorite forms into OutfitCannon fav-form buffer for DLL import. Returns "ok:…" or an error.
string Function LoadFavoriteFormsFromDll(Actor akTarget, int aiKind, int aiIndex)
	OutfitCannon.ClearFavForms()
	if !akTarget
		return "No target"
	endif
	; Clones remapped in DLL — see QueryFavoritesFromDll note about formId < 0.
	int filled = StorageUtil.GetIntValue(akTarget, FavCountKey(aiKind), 0)
	if aiIndex < 0 || aiIndex >= filled
		return "Favorite missing"
	endif
	string key = FavKey(aiKind, aiIndex)
	int n = StorageUtil.FormListCount(akTarget, key)
	int i = 0
	while i < n
		Form f = StorageUtil.FormListGet(akTarget, key, i)
		if f
			OutfitCannon.AddFavForm(f)
		endif
		i += 1
	endwhile
	return "ok"
EndFunction

; Forgets one NDND favorite. Leaves the chest, today's pick and their clothes alone. aiShown is how many favorites
; the editor was showing: if that has changed, aiIndex may be a different outfit now. Returns "ok" or an error.
string Function DeleteFavoriteFromDll(Actor akTarget, int aiKind, int aiIndex, int aiShown)
	if !akTarget
		return "No target"
	endif
	ndnd_RandomHomeScript ndnd = GetNdnd()
	if !ndnd
		return "NDND missing"
	endif
	nwsFollowerSetsScript sets = GetSets()
	if !sets || !IsNffEligible(akTarget, sets)
		return "Not wearing NFF outfit"
	endif
	int filled = NdndFavCount(akTarget, aiKind)
	int shown = filled
	int cap = NdndMaxFavorites()
	if shown > cap
		shown = cap
	endif
	if shown != aiShown || aiIndex < 0 || aiIndex >= shown
		return "Favorites changed - nothing deleted"
	endif

	int pos = StorageUtil.GetIntValue(akTarget, CyclePosKey(aiKind), 0)
	int src = StorageUtil.GetIntValue(akTarget, LastSrcKey(aiKind), 0)
	ndnd.RemoveFavoriteAt(akTarget, aiKind, aiIndex)
	if NdndFavCount(akTarget, aiKind) != filled - 1
		return "New Day New Duds could not delete that favorite"
	endif

	; NDND leaves these pointing at the old numbers, so its next new day would skip a favorite.
	if pos > aiIndex
		StorageUtil.SetIntValue(akTarget, CyclePosKey(aiKind), pos - 1)
	endif
	; LastSrc is the worn favorite's index + 1, or 0 for a look that isn't a favorite.
	if src == aiIndex + 1
		StorageUtil.SetIntValue(akTarget, LastSrcKey(aiKind), 0)
	elseif src > aiIndex + 1
		StorageUtil.SetIntValue(akTarget, LastSrcKey(aiKind), src - 1)
	endif
	ndnd.RefreshFavCap(akTarget)
	return "ok"
EndFunction

; Loads NDND today's pick into the fav-form buffer for DLL preview sync.
string Function LoadPickFormsFromDll(Actor akTarget, int aiKind)
	OutfitCannon.ClearFavForms()
	if !akTarget
		return "No target"
	endif
	string key = PickKey(aiKind)
	int n = StorageUtil.FormListCount(akTarget, key)
	if n <= 0
		return "No pick"
	endif
	int i = 0
	while i < n
		Form f = StorageUtil.FormListGet(akTarget, key, i)
		if f
			OutfitCannon.AddFavForm(f)
		endif
		i += 1
	endwhile
	return "ok"
EndFunction

; Loads what the follower would wear for aiKind: everything in that NFF chest, or only today's pick when
; NDND manages that kind (same rule as its CollectForms). "ok" with no forms means the chest is empty.
string Function LoadKindFormsFromDll(Actor akTarget, int aiKind)
	OutfitCannon.ClearFavForms()
	nwsFollowerSetsScript sets = GetSets()
	if !sets || !IsNffEligible(akTarget, sets)
		return "Not wearing an NFF outfit"
	endif
	ObjectReference chest = ChestFor(akTarget, aiKind, sets)
	if !chest
		return "NFF outfit records missing"
	endif
	int n = chest.GetNumItems()
	if NdndManages(aiKind)
		string key = PickKey(aiKind)
		int found = 0
		int p = 0
		while p < n
			Form pick = chest.GetNthForm(p)
			if pick as Armor && StorageUtil.FormListFind(akTarget, key, pick) >= 0
				OutfitCannon.AddFavForm(pick)
				found += 1
			endif
			p += 1
		endwhile
		if found > 0
			return "ok:pick"
		endif
	endif
	int i = 0
	while i < n
		Form f = chest.GetNthForm(i)
		if f as Armor
			OutfitCannon.AddFavForm(f)
		endif
		i += 1
	endwhile
	return "ok:chest"
EndFunction

; True when NDND is on and set to pick outfits for this kind.
bool Function NdndManages(int kind)
	ndnd_RandomHomeScript ndnd = GetNdnd()
	if !ndnd || !ndnd.Active
		return false
	endif
	if kind == OUTFIT_HOME
		return ndnd.RandomizeHome
	elseif kind == OUTFIT_TOWN
		return ndnd.RandomizeTown
	endif
	return ndnd.RandomizeNormal
EndFunction

; NFF original default (baseOutfits[slot]) — NOT ActorBase.GetOutfit, which SetOutfit overwrites
; with the current Home/Town/Normal custom outfit. Returns ok:nff / ok:actorbase / error.
string Function LoadDefaultOutfitFormsFromDll(Actor akTarget)
	OutfitCannon.ClearFavForms()
	if !akTarget
		return "No target"
	endif

	nwsFollowerSetsScript sets = GetSets()
	if sets && akTarget.IsInFaction(sets.nwsFF_storedFac)
		int slot = FollowerSlot(akTarget, sets)
		if slot < 0
			return "Not an NFF follower"
		endif
		if !sets.baseOutfits || slot >= sets.baseOutfits.Length
			return "NFF original outfit missing"
		endif
		Outfit orig = sets.baseOutfits[slot] as Outfit
		if !orig
			return "NFF original outfit missing"
		endif
		int n = orig.GetNumParts()
		int i = 0
		while i < n
			Form f = orig.GetNthPart(i)
			if f
				OutfitCannon.AddFavForm(f)
			endif
			i += 1
		endwhile
		return "ok:nff"
	endif

	; Non-NFF: DLL reads TESNPC::defaultOutfit directly.
	return "ok:actorbase"
EndFunction

; Surprise Me! for the session target when aiKind matches what they are wearing.
string Function SurpriseRandomFromDll(Actor akTarget, int aiKind)
	if !akTarget
		return "No target"
	endif
	ndnd_RandomHomeScript ndnd = GetNdnd()
	if !ndnd
		return "NDND missing"
	endif
	if !ndnd.Active
		return "New Day New Duds is off"
	endif
	int worn = GetWornOutfitKind(akTarget)
	if worn < 0
		return "Not wearing NFF outfit"
	endif
	if worn != aiKind
		return "Wrong outfit category"
	endif
	if !NdndManages(aiKind)
		return "New Day New Duds isn't set to randomize that outfit"
	endif
	; Same args as DialogSurprise / Surprise Me! — force random, worn category only.
	if !ndnd.Roll(akTarget, true, true, true, true)
		return "New Day New Duds could not pick a random outfit"
	endif
	return "ok"
EndFunction

bool Function IsNffEligible(Actor akTarget, nwsFollowerSetsScript sets)
	if !akTarget || !sets || !akTarget.IsInFaction(sets.nwsFF_storedFac)
		return false
	endif
	int rank = akTarget.GetFactionRank(sets.nwsFF_OutTypeFac)
	return rank >= OUTFIT_NORMAL && rank <= OUTFIT_HOME
EndFunction

; Detect house mannequins by actor base / script — not race.
; Race fails with Personalized Mannequins and CK "Use Traits" template replacers that swap appearance.
; Worn gear persists in MannequinActivatorSCRIPT ArmorSlot* via OnItemAdded / OnObjectUnequipped.
bool Function IsHouseMannequin(Actor akTarget)
	if !akTarget
		return false
	endif
	; Hylios / USSEP / vanilla keep this script name.
	if akTarget as MannequinActivatorSCRIPT
		return true
	endif
	ActorBase base = akTarget.GetActorBase()
	if !base
		return false
	endif
	if IsMannequinBase(base, 0x00089A85, "Skyrim.esm")
		return true
	endif
	; Hearthfire player-home mannequins.
	if IsMannequinBase(base, 0x00015D5D, "HearthFires.esm")
		return true
	endif
	if IsMannequinBase(base, 0x00008B32, "HearthFires.esm")
		return true
	endif
	; Dragonborn dungeon display mannequins (same ArmorSlot script).
	if IsMannequinBase(base, 0x0002A378, "Dragonborn.esm")
		return true
	endif
	if IsMannequinBase(base, 0x0002A379, "Dragonborn.esm")
		return true
	endif
	if IsMannequinBase(base, 0x0002A37A, "Dragonborn.esm")
		return true
	endif
	; Hylios Female Mannequins ESL actor bases + Manakin* races.
	int hid = 0x800
	while hid <= 0x807
		if IsMannequinBase(base, hid, "HyliosFemaleMannequins.esp")
			return true
		endif
		hid += 1
	endwhile
	Race r = akTarget.GetRace()
	if r
		string redid = r.GetFormEditorID()
		if redid && StringUtil.Find(redid, "Manakin") == 0
			return true
		endif
	endif
	return false
EndFunction

bool Function IsMannequinBase(ActorBase akBase, int aiLocalId, string asPlugin)
	ActorBase known = Game.GetFormFromFile(aiLocalId, asPlugin) as ActorBase
	return known && akBase == known
EndFunction

; Replace mannequin inventory armor so ArmorSlot* updates and EquipCurrentArmor survives cell load.
; Old armor is destroyed (base-form display copies) — not dumped into the player inventory. Cap is 10 pieces.
;
; USSEP OnItemAdded rejects adds when its internal ArmorSlot[] is full/duplicate and silently
; RemoveItem's them to the player. That array is cleared by OnObjectUnequipped → RemoveFromArmorSlot,
; not by assigning EmptySlot to ArmorSlot01–10 after ConvertArmorSlots. Unequip first, wait, then
; wipe the legacy properties, then destroy inventory, wait again, then AddItem.
;
; Hylios (and some USSEP builds) EquipCurrentArmor starts with UnequipAll. That fires
; OnObjectUnequipped → RemoveFromArmorSlot for every piece, so a trailing EquipCurrentArmor
; call leaves the dummy naked (flash-equip then strip). Do not call it from here.
; OnItemAdded + an explicit EquipItem pass after a short wait is enough for live dress and slots.
; EquipItem preventRemoval=false so a later re-apply can UnequipItem and clear USSEP slots.
string Function SaveMannequin(Actor akTarget, Form[] pieces, int count)
	if !akTarget
		return "No target"
	endif
	; Vanilla ArmorSlot01–10 — truncate instead of hard-failing so Vacuum→Cannon still dresses.
	int dropped = 0
	if count > MAX_MANNEQUIN
		dropped = count - MAX_MANNEQUIN
		count = MAX_MANNEQUIN
	endif

	Form[] toRemove = Utility.CreateFormArray(akTarget.GetNumItems())
	int nRemove = 0
	int i = 0
	int nItems = akTarget.GetNumItems()
	while i < nItems
		Form f = akTarget.GetNthForm(i)
		if f as Armor
			toRemove[nRemove] = f
			nRemove += 1
		endif
		i += 1
	endwhile

	; Unequip first so USSEP OnObjectUnequipped clears ArmorSlot[] before we AddItem again.
	i = 0
	while i < nRemove
		Form f = toRemove[i]
		if f && akTarget.IsEquipped(f)
			akTarget.UnequipItem(f, false, true)
		endif
		i += 1
	endwhile
	Utility.WaitMenuMode(0.2)

	MannequinActivatorSCRIPT manni = akTarget as MannequinActivatorSCRIPT
	if manni
		; Wipe legacy ArmorSlot01–10. ClearArmorSlots is Hylios-only — not on USSEP.
		Form empty = manni.EmptySlot
		manni.ArmorSlot01 = empty
		manni.ArmorSlot02 = empty
		manni.ArmorSlot03 = empty
		manni.ArmorSlot04 = empty
		manni.ArmorSlot05 = empty
		manni.ArmorSlot06 = empty
		manni.ArmorSlot07 = empty
		manni.ArmorSlot08 = empty
		manni.ArmorSlot09 = empty
		manni.ArmorSlot10 = empty
	endif

	i = 0
	while i < nRemove
		Form f = toRemove[i]
		; The player's own items go back to them first; afterwards toRemove lists only those.
		bool returned = OutfitCannon.ReturnPiece(akTarget, f)
		int c = akTarget.GetItemCount(f)
		if c > 0
			; Destroy display copies — never move them to the player.
			akTarget.RemoveItem(f, c, true, None)
		endif
		if !returned
			toRemove[i] = None
		endif
		i += 1
	endwhile

	; Let unequip / OnItemRemoved finish before we refill (avoids duplicate-slot bounce).
	Utility.WaitMenuMode(0.2)

	; Belt-and-suspenders: clear properties again in case a deferred unequip rewrote one.
	if manni
		Form empty2 = manni.EmptySlot
		manni.ArmorSlot01 = empty2
		manni.ArmorSlot02 = empty2
		manni.ArmorSlot03 = empty2
		manni.ArmorSlot04 = empty2
		manni.ArmorSlot05 = empty2
		manni.ArmorSlot06 = empty2
		manni.ArmorSlot07 = empty2
		manni.ArmorSlot08 = empty2
		manni.ArmorSlot09 = empty2
		manni.ArmorSlot10 = empty2
	endif

	; Refill slots via OnItemAdded only — no EquipItem yet (avoids the flash-then-strip race).
	i = 0
	while i < count
		if pieces[i]
			; A returned item that is still part of the outfit is taken again, not copied.
			bool again = IndexOf(toRemove, nRemove, pieces[i]) >= 0
			if !OutfitCannon.GivePiece(akTarget, pieces[i], akTarget, again)
				akTarget.AddItem(pieces[i], 1, true)
			endif
		endif
		i += 1
	endwhile

	; OnItemAdded is often deferred until this stack yields — wait, then force-equip.
	Utility.WaitMenuMode(0.2)

	i = 0
	while i < count
		if pieces[i] && akTarget.GetItemCount(pieces[i]) > 0
			; No preventRemoval — re-apply must be able to UnequipItem to clear USSEP slots.
			akTarget.EquipItem(pieces[i], false, true)
		endif
		i += 1
	endwhile

	if dropped > 0
		Note("Saved " + count + " pieces to mannequin (dropped " + dropped + " - max " + MAX_MANNEQUIN + ")")
	else
		Note("Saved " + count + " pieces to mannequin")
	endif
	return "ok:mannequin"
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

string Function OutfitKeyName(int kind)
	if kind == OUTFIT_HOME
		return "home"
	elseif kind == OUTFIT_TOWN
		return "town"
	endif
	return "normal"
EndFunction

string Function FavKey(int kind, int index)
	return "ndnd_" + OutfitKeyName(kind) + "_fav_" + index
EndFunction

string Function FavCountKey(int kind)
	return "ndnd_" + OutfitKeyName(kind) + "_fav_count"
EndFunction

string Function CyclePosKey(int kind)
	return "ndnd_" + OutfitKeyName(kind) + "_cycle_pos"
EndFunction

string Function LastSrcKey(int kind)
	return "ndnd_" + OutfitKeyName(kind) + "_last_src"
EndFunction

bool Function NdndPresent()
	return Game.GetFormFromFile(0x800, "NewDayNewDuds.esp")
EndFunction

ndnd_RandomHomeScript Function GetNdnd()
	return Game.GetFormFromFile(0x800, "NewDayNewDuds.esp") as ndnd_RandomHomeScript
EndFunction

int Function NdndMaxFavorites()
	ndnd_RandomHomeScript ndnd = GetNdnd()
	if ndnd && ndnd.MaxFavorites >= 1
		int cap = ndnd.MaxFavorites
		if cap > 20
			return 20
		endif
		return cap
	endif
	return 6
EndFunction

int Function NdndFavCount(Actor akTarget, int kind)
	if !akTarget
		return 0
	endif
	ndnd_RandomHomeScript ndnd = GetNdnd()
	if ndnd
		return ndnd.FavCountFor(akTarget, kind)
	endif
	int count = StorageUtil.GetIntValue(akTarget, FavCountKey(kind), 0)
	if count < 0
		return 0
	endif
	if count > 20
		return 20
	endif
	return count
EndFunction

Function WriteFavoriteForms(Actor akTarget, int kind, int index, Form[] pieces, int count)
	string key = FavKey(kind, index)
	StorageUtil.FormListClear(akTarget, key)
	int i = 0
	while i < count
		if pieces[i]
			StorageUtil.FormListAdd(akTarget, key, pieces[i], false)
		endif
		i += 1
	endwhile
EndFunction

; Mirror NDND MarkFavoriteAsCurrent so New Day advances past this look.
Function MarkFavoriteCurrent(Actor akTarget, int kind, int favIndex)
	ndnd_RandomHomeScript ndnd = GetNdnd()
	if ndnd
		ndnd.MarkFavoriteAsCurrent(akTarget, kind, favIndex)
		return
	endif
	int usable = NdndFavCount(akTarget, kind)
	int cap = NdndMaxFavorites()
	if usable > cap
		usable = cap
	endif
	if favIndex < 0 || usable <= 0
		return
	endif
	StorageUtil.SetIntValue(akTarget, LastSrcKey(kind), favIndex + 1)
	if favIndex >= usable
		return
	endif
	int span = usable + 1
	StorageUtil.SetIntValue(akTarget, CyclePosKey(kind), (favIndex + 1) % span)
EndFunction

; Message box for the Outfit Cannon spell, which has no window to ask in. Returns OTHERS_*; OTHERS_ASK = cancelled.
int Function ConfirmChestReplace(int aiCount)
	Message prompt = Game.GetFormFromFile(0x808, "OutfitCannon.esp") as Message
	if prompt
		; Button order is set in Tools/PluginGen.
		int button = prompt.Show(aiCount as float)
		if button == 0
			return OTHERS_KEEP
		elseif button == 1
			return OTHERS_DESTROY
		endif
	endif
	Note("Outfit not applied")
	return OTHERS_ASK
EndFunction

; How many items in the chest are not part of the outfit being saved.
int Function CountOtherItems(ObjectReference akChest, Form[] pieces, int count)
	int total = 0
	int i = 0
	int n = akChest.GetNumItems()
	while i < n
		Form f = akChest.GetNthForm(i)
		if f && IndexOf(pieces, count, f) < 0
			total += akChest.GetItemCount(f)
		endif
		i += 1
	endwhile
	return total
EndFunction

; Moves everything CountOtherItems counted to akDest, or destroys it if akDest is None. Leaves the outfit's own pieces alone, so a tempered or
; enchanted copy the player put in the chest survives.
Function RemoveOtherItems(ObjectReference akChest, Form[] pieces, int count, ObjectReference akDest)
	int n = akChest.GetNumItems()
	Form[] others = Utility.CreateFormArray(n)
	int found = 0
	int i = 0
	while i < n
		Form f = akChest.GetNthForm(i)
		if f && IndexOf(pieces, count, f) < 0
			others[found] = f
			found += 1
		endif
		i += 1
	endwhile
	i = 0
	while i < found
		akChest.RemoveItem(others[i], akChest.GetItemCount(others[i]), true, akDest)
		i += 1
	endwhile
EndFunction

; Moves in the pieces picked from the player's inventory, and copies of any others the chest lacks.
Function FillChest(Actor akTarget, ObjectReference akChest, Form[] pieces, int count)
	int i = 0
	while i < count
		if pieces[i] && !OutfitCannon.GivePiece(akTarget, pieces[i], akChest) && akChest.GetItemCount(pieces[i]) <= 0
			akChest.AddItem(pieces[i], 1, true)
		endif
		i += 1
	endwhile
EndFunction

; aiFavIndex: -2 = pick only, -1 = append, >=0 = overwrite.
string Function SaveNff(Actor akTarget, int kind, Form[] pieces, int count, nwsFollowerSetsScript sets, int aiFavIndex = -2, int aiOthers = 0, bool abWearNow = true)
	bool wear = abWearNow || akTarget.GetFactionRank(sets.nwsFF_OutTypeFac) == kind
	; WriteList refuses these too, but by then the chest and favorites would already be changed.
	if wear && (akTarget.IsInCombat() || akTarget.IsBleedingOut())
		return "Can't change their outfit during combat"
	endif
	ObjectReference chest = ChestFor(akTarget, kind, sets)
	LeveledItem list = CustomList(akTarget, sets)
	Outfit custom = CustomOutfit(akTarget, sets)
	if !chest || !list || !custom || !sets.nwsFFBlankOutfit
		return "NFF outfit records missing"
	endif

	bool ndnd = NdndPresent()
	if ndnd
		int i = 0
		int favWritten = -1
		if aiFavIndex != -2
			int filled = NdndFavCount(akTarget, kind)
			int cap = NdndMaxFavorites()
			if aiFavIndex < 0
				; Append next empty.
				if filled >= cap
					return "Favorite slots full (" + filled + "/" + cap + ")"
				endif
				WriteFavoriteForms(akTarget, kind, filled, pieces, count)
				StorageUtil.SetIntValue(akTarget, FavCountKey(kind), filled + 1)
				favWritten = filled
			else
				if aiFavIndex > filled
					return "Favorite slot out of range"
				endif
				if aiFavIndex == filled
					if filled >= cap
						return "Favorite slots full (" + filled + "/" + cap + ")"
					endif
					WriteFavoriteForms(akTarget, kind, filled, pieces, count)
					StorageUtil.SetIntValue(akTarget, FavCountKey(kind), filled + 1)
					favWritten = filled
				else
					WriteFavoriteForms(akTarget, kind, aiFavIndex, pieces, count)
					favWritten = aiFavIndex
				endif
			endif
			MarkFavoriteCurrent(akTarget, kind, favWritten)
		endif

		; Ensure draft pieces are in the chest; keep wardrobe pool. After the favorite checks above, so a refused
		; save never takes the player's items.
		FillChest(akTarget, chest, pieces, count)

		string key = PickKey(kind)
		StorageUtil.FormListClear(akTarget, key)
		i = 0
		while i < count
			if pieces[i]
				StorageUtil.FormListAdd(akTarget, key, pieces[i], false)
			endif
			i += 1
		endwhile
		if !wear
			Note("Saved " + count + " pieces to " + KindName(kind) + " for later")
			return "ok:stored"
		endif
		int written = WriteListPicked(akTarget, list, custom, sets, pieces, count)
		if written < 0
			return "Could not write NFF list"
		endif
		if favWritten >= 0
			Note("Saved " + count + " pieces to " + KindName(kind) + " favorite #" + (favWritten + 1))
			return "ok:nff+ndnd+fav"
		endif
		Note("Saved " + count + " pieces to NFF+" + KindName(kind) + " (NDND today)")
		return "ok:nff+ndnd"
	endif

	; NFF only: the chest is the outfit, so anything else in it has to go.
	int others = CountOtherItems(chest, pieces, count)
	if others > 0
		if aiOthers != OTHERS_KEEP && aiOthers != OTHERS_DESTROY
			return "confirm:" + others
		endif
		if aiOthers == OTHERS_KEEP
			RemoveOtherItems(chest, pieces, count, Game.GetPlayer())
			Note(others + " item(s) moved from the chest to your inventory")
		else
			RemoveOtherItems(chest, pieces, count, None)
		endif
	endif
	FillChest(akTarget, chest, pieces, count)
	if !wear
		Note("Saved " + count + " pieces to NFF " + KindName(kind) + " for later")
		return "ok:stored"
	endif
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
		return -1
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
