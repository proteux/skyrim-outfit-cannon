Scriptname OutfitCannon Hidden

; Native entry points implemented by OutfitCannon.dll

Function OpenComposer(Actor akTarget) Global Native
bool Function VacuumOutfit(Actor akTarget) Global Native
bool Function CannonOutfit(Actor akTarget) Global Native
Form Function GetPendingPiece(int aiIndex) Global Native
int Function GetPendingPieceCount() Global Native
Function ClearPendingPieces() Global Native
