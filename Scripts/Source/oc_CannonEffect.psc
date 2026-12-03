Scriptname oc_CannonEffect extends ActiveMagicEffect

oc_MainQuest Property MainQuest Auto

Event OnEffectStart(Actor akTarget, Actor akCaster)
	Actor subject = MainQuest.ResolveAimActor(akTarget)
	if !subject || subject == akCaster
		Debug.Notification("Aim at an NPC")
		return
	endif
	if OutfitCannon.CannonOutfit(subject)
		MainQuest.Note("Outfit applied")
	else
		MainQuest.Note("No outfit in clipboard")
	endif
EndEvent
