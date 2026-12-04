; Compile-only stub so we can detect house mannequins via cast (USSEP / Hylios keep this name)
; and call ClearArmorSlots / EquipCurrentArmor from SaveMannequin.
Scriptname MannequinActivatorSCRIPT extends Actor

Form Property EmptySlot Auto
Form Property ArmorSlot01 Auto
Form Property ArmorSlot02 Auto
Form Property ArmorSlot03 Auto
Form Property ArmorSlot04 Auto
Form Property ArmorSlot05 Auto
Form Property ArmorSlot06 Auto
Form Property ArmorSlot07 Auto
Form Property ArmorSlot08 Auto
Form Property ArmorSlot09 Auto
Form Property ArmorSlot10 Auto

; Hylios / USSEP — wipe ArmorSlot01–10 without going through unequip events.
Function ClearArmorSlots()
EndFunction

Function EquipCurrentArmor()
EndFunction
