Scriptname oc_CannonEffect extends ActiveMagicEffect

oc_MainQuest Property MainQuest Auto

Event OnEffectStart(Actor akTarget, Actor akCaster)
	OutfitCannon.LogMessage("CannonEffect cast")
	Actor subject = MainQuest.ResolveAimActor(akTarget)
	if !subject || subject == akCaster
		MainQuest.Note("Aim at an NPC")
		return
	endif
	if OutfitCannon.CannonOutfit(subject)
		MainQuest.Note("Outfit applied")
	else
		MainQuest.Note("No outfit in clipboard")
	endif
EndEvent
