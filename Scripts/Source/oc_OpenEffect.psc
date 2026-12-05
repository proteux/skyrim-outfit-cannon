Scriptname oc_OpenEffect extends ActiveMagicEffect

oc_MainQuest Property MainQuest Auto

Event OnEffectStart(Actor akTarget, Actor akCaster)
	OutfitCannon.LogMessage("OpenEffect cast")
	; Self spell: akTarget is the player — resolve whoever we're looking at.
	Actor subject = MainQuest.ResolveAimActor(None)
	if !subject || subject == akCaster
		MainQuest.Note("Look at an NPC first")
		return
	endif
	OutfitCannon.OpenComposer(subject)
EndEvent
