Scriptname oc_OpenEffect extends ActiveMagicEffect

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
	OutfitCannon.OpenComposer(subject)
EndEvent
