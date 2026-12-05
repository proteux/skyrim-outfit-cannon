Scriptname oc_VacuumEffect extends ActiveMagicEffect

oc_MainQuest Property MainQuest Auto

Event OnEffectStart(Actor akTarget, Actor akCaster)
	OutfitCannon.LogMessage("VacuumEffect cast")
	; Self spell: akTarget is the player — resolve whoever we're looking at.
	Actor subject = MainQuest.ResolveAimActor(None)
	if !subject || subject == akCaster
		MainQuest.Note("Look at an NPC first")
		return
	endif
	if OutfitCannon.VacuumOutfit(subject)
		MainQuest.Note("Outfit copied")
	else
		MainQuest.Note("Could not copy outfit")
	endif
EndEvent
