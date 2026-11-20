Scriptname oc_CannonEffect extends ActiveMagicEffect

oc_MainQuest Property MainQuest Auto

Event OnEffectStart(Actor akTarget, Actor akCaster)
	Actor subject = MainQuest.LastWatched
	if !subject
		subject = Game.GetCurrentCrosshairRef() as Actor
	endif
	if !subject
		Debug.Notification("Look at an NPC first")
		return
	endif
	if OutfitCannon.CannonOutfit(subject)
		MainQuest.Note("Outfit applied")
	else
		MainQuest.Note("No outfit in clipboard")
	endif
EndEvent
