Scriptname oc_CannonEffect extends ActiveMagicEffect

oc_MainQuest Property MainQuest Auto

Event OnEffectStart(Actor akTarget, Actor akCaster)
	OutfitCannon.LogMessage("CannonEffect cast")
	Actor subject = MainQuest.ResolveAimActor(None)
	if !subject || subject == akCaster
		MainQuest.Note("Look at an NPC first")
		return
	endif
	if OutfitCannon.CannonOutfit(subject)
		MainQuest.Note("Outfit applied")
	else
		MainQuest.Note("No outfit in clipboard")
	endif
EndEvent
