Scriptname OutfitCannon Hidden

; Native entry points implemented by OutfitCannon.dll

Function OpenComposer(Actor akTarget) Global Native
bool Function VacuumOutfit(Actor akTarget) Global Native
bool Function CannonOutfit(Actor akTarget) Global Native
Form Function GetPendingPiece(int aiIndex) Global Native
int Function GetPendingPieceCount() Global Native
Function ClearPendingPieces() Global Native

; Writes to OutfitCannon.log (SKSE). Used for aim-resolve diagnostics.
Function LogMessage(string asText) Global Native

; Favorite-query buffer filled by oc_MainQuest.QueryFavoritesFromDll / LoadFavoriteFormsFromDll
Function ReportFavMeta(int aiCount, int aiMax) Global Native
Function ReportFavPieceCount(int aiIndex, int aiPieces) Global Native
Function ReportFavKindCount(int aiKind, int aiCount) Global Native
Function ReportWornKind(int aiKind) Global Native
Function ClearFavForms() Global Native
Function AddFavForm(Form akForm) Global Native
