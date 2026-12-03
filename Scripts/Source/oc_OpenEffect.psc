Scriptname oc_OpenEffect extends ActiveMagicEffect

oc_MainQuest Property MainQuest Auto

Event OnEffectStart(Actor akTarget, Actor akCaster)
	OutfitCannon.LogMessage("OpenEffect cast")
	Actor subject = MainQuest.ResolveAimActor(akTarget)
	if !subject || subject == akCaster
		MainQuest.Note("Look at an NPC first")
		return
	endif
	OutfitCannon.OpenComposer(subject)
EndEvent
