Scriptname oc_PlayerAlias extends ReferenceAlias

oc_MainQuest Property MainQuest Auto

Event OnInit()
	if MainQuest
		MainQuest.Startup()
	endif
EndEvent

Event OnPlayerLoadGame()
	if MainQuest
		MainQuest.Startup()
	endif
EndEvent
