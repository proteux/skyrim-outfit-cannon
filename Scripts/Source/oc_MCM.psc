Scriptname oc_MCM extends SKI_ConfigBase

oc_MainQuest Property MainQuest Auto

int OID_Active

Event OnConfigInit()
	Pages = new string[1]
	Pages[0] = "Outfit Cannon"
EndEvent

Event OnPageReset(string page)
	SetCursorFillMode(TOP_TO_BOTTOM)
	AddHeaderOption("Outfit Cannon " + MainQuest.MOD_VERSION)
	OID_Active = AddToggleOption("Mod active", MainQuest.Active)
	AddTextOption("NFF", "Optional soft dependency", OPTION_FLAG_DISABLED)
	AddTextOption("NDND", "Optional — today's pick on Save", OPTION_FLAG_DISABLED)
EndEvent

Event OnOptionSelect(int option)
	if option == OID_Active
		MainQuest.Active = !MainQuest.Active
		OutfitCannon.SetReapplyEnabled(MainQuest.Active)
		SetToggleOptionValue(OID_Active, MainQuest.Active)
	endif
EndEvent
