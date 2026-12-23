Scriptname ndnd_RandomHomeScript extends Quest Hidden

; Compile-only stub for soft-dep calls into New Day New Duds.
; Never ship this .pex.

bool Property Active = true Auto
bool Property RandomizeHome = true Auto
bool Property RandomizeTown = false Auto
bool Property RandomizeNormal = false Auto
int Property MaxFavorites = 6 Auto

int Function FavCountFor(Actor akActor, int kind)
	return 0
EndFunction

Function MarkFavoriteAsCurrent(Actor akActor, int kind, int favIndex)
EndFunction

; Moves later favorites down a number and lowers the count.
Function RemoveFavoriteAt(Actor akActor, int kind, int index)
EndFunction

; Updates the "can't remember any more looks" faction rank.
Function RefreshFavCap(Actor akActor)
EndFunction

; Same core as Surprise Me! / DialogSurprise (worn-only + force random + allow busy).
bool Function Roll(Actor akActor, bool abNotify = true, bool abWornOnly = false, bool abForceRandom = false, bool abAllowBusy = false)
	return false
EndFunction
