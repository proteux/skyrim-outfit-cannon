Scriptname ndnd_RandomHomeScript extends Quest Hidden

; Compile-only stub for soft-dep calls into New Day New Duds.
; Never ship this .pex.

int Property MaxFavorites = 6 Auto

int Function FavCountFor(Actor akActor, int kind)
	return 0
EndFunction

Function MarkFavoriteAsCurrent(Actor akActor, int kind, int favIndex)
EndFunction
