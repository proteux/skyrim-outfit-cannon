Scriptname OutfitCannon Hidden

; Native entry points implemented by OutfitCannon.dll

Function OpenComposer(Actor akTarget) Global Native
bool Function VacuumOutfit(Actor akTarget) Global Native
bool Function CannonOutfit(Actor akTarget) Global Native
; Mirrors "Mod active": false stops putting saved outfits back on NPCs when they load.
Function SetReapplyEnabled(bool abEnabled) Global Native
Form Function GetPendingPiece(int aiIndex) Global Native
int Function GetPendingPieceCount() Global Native
Function ClearPendingPieces() Global Native

; Moves the player's own item to akDest if it was picked from their inventory for this save, or abForce is set.
; False = nothing moved: add a copy instead.
bool Function GivePiece(Actor akTarget, Form akPiece, ObjectReference akDest, bool abForce = false) Global Native
; Gives the player back an item GivePiece put on akTarget. False if it wasn't theirs. Call before destroying gear.
bool Function ReturnPiece(Actor akTarget, Form akPiece) Global Native

; Writes to OutfitCannon.log (SKSE). Used for aim-resolve diagnostics.
Function LogMessage(string asText) Global Native
Function LogAim(string asVia, ObjectReference akCross, Actor akPicked) Global Native

; Resolve a house/Hylios mannequin near an activate trig or other non-actor aim ref.
Actor Function FindNearbyMannequin(ObjectReference akCenter, float afRadius = 512.0) Global Native

; False for animals and creatures.
bool Function CanWearOutfit(Actor akActor) Global Native

; Camera look-cone pick past crosshair range (Self spells). Distance in game units (~21.3 per foot).
Actor Function LookPickActor(float afMaxDistance = 4096.0) Global Native

; Favorite-query buffer filled by oc_MainQuest.QueryFavoritesFromDll / LoadFavoriteFormsFromDll
Function ReportFavMeta(int aiCount, int aiMax) Global Native
Function ReportFavPieceCount(int aiIndex, int aiPieces) Global Native
Function ReportFavKindCount(int aiKind, int aiCount) Global Native
Function ReportWornKind(int aiKind) Global Native
; True when NDND is on and set to randomize this kind. Its Surprise Me! refuses the others.
Function ReportKindRandomized(int aiKind, bool abRandomized) Global Native
Function ClearFavForms() Global Native
Function AddFavForm(Form akForm) Global Native
