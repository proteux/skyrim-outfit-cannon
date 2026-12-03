Scriptname oc_VacuumEffect extends ActiveMagicEffect

oc_MainQuest Property MainQuest Auto

Event OnEffectStart(Actor akTarget, Actor akCaster)
	OutfitCannon.LogMessage("VacuumEffect cast")
	Actor subject = MainQuest.ResolveAimActor(akTarget)
	if !subject || subject == akCaster
		MainQuest.Note("Aim at an NPC")
		return
	endif
	if OutfitCannon.VacuumOutfit(subject)
		MainQuest.Note("Outfit copied")
	else
		MainQuest.Note("Could not copy outfit")
	endif
EndEvent
