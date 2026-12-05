Scriptname oc_CannonEffect extends ActiveMagicEffect

oc_MainQuest Property MainQuest Auto

Event OnEffectStart(Actor akTarget, Actor akCaster)
	OutfitCannon.LogMessage("CannonEffect cast")
	; Self spell: akTarget is the player — resolve whoever we're looking at.
	Actor subject = MainQuest.ResolveAimActor(None)
	if !subject || subject == akCaster
		MainQuest.Note("Look at an NPC first")
		return
	endif
	; Persist is async — success/failure Notes come from SaveOutfit / CannonOutfit callback.
	if OutfitCannon.CannonOutfit(subject)
		MainQuest.Note("Applying outfit...")
	else
		MainQuest.Note("No outfit in clipboard")
	endif
EndEvent
