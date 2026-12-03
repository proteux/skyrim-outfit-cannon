Scriptname oc_VacuumEffect extends ActiveMagicEffect

oc_MainQuest Property MainQuest Auto

Event OnEffectStart(Actor akTarget, Actor akCaster)
	Actor subject = MainQuest.ResolveAimActor(akTarget)
	if !subject || subject == akCaster
		Debug.Notification("Aim at an NPC")
		return
	endif
	if OutfitCannon.VacuumOutfit(subject)
		MainQuest.Note("Outfit copied")
	else
		MainQuest.Note("Could not copy outfit")
	endif
EndEvent
