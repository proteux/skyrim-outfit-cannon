using Mutagen.Bethesda;
using Mutagen.Bethesda.Plugins;
using Mutagen.Bethesda.Plugins.Binary.Parameters;
using Mutagen.Bethesda.Plugins.Records;
using Mutagen.Bethesda.Skyrim;

var outputPath = args.Length > 0
    ? args[0]
    : Path.GetFullPath(Path.Combine(AppContext.BaseDirectory, "..", "..", "..", "..", "..", "dist", "OutfitCannon.esp"));

var modKey = ModKey.FromFileName("OutfitCannon.esp");
var skyrimKey = ModKey.FromFileName("Skyrim.esm");

var mod = new SkyrimMod(modKey, SkyrimRelease.SkyrimSE);
FormKey Key(uint id) => new(modKey, id);
FormKey SkyrimForm(uint id) => new(skyrimKey, id);

var quest = new Quest(Key(0x800), SkyrimRelease.SkyrimSE)
{
    EditorID = "oc_MainQuest",
    Name = "Outfit Cannon",
    Flags = Quest.Flag.StartGameEnabled,
    Priority = 50,
};
quest.Stages.Add(new QuestStage { Index = 10, Flags = QuestStage.Flag.StartUpStage });

var playerAlias = new QuestAlias
{
    Name = "PlayerAlias",
    ID = 0,
    Type = QuestAlias.TypeEnum.Reference,
    Flags = QuestAlias.Flag.AllowReserved,
};
playerAlias.ForcedReference.SetTo(SkyrimForm(0x14)); // PlayerRef
quest.Aliases.Add(playerAlias);

var openEffect = MakePowerEffect(Key(0x801), "oc_OpenEffect", "Outfit Editor");
var openPower = MakePower(Key(0x802), "oc_OpenPower", "Outfit Editor",
    "Look at an NPC or mannequin, then cast to open the Outfit Composer aimed at them.", openEffect);

var mcm = new Quest(Key(0x803), SkyrimRelease.SkyrimSE)
{
    EditorID = "oc_MCM",
    Name = "Outfit Cannon",
    Flags = Quest.Flag.StartGameEnabled,
    Priority = 30,
};

// Self + crosshair resolve (same as Outfit Editor) so mannequin activate trigs work —
// TargetActor spells cannot lock non-actor Hylios/vanilla mannequin triggers.
var vacuumEffect = MakePowerEffect(Key(0x804), "oc_VacuumEffect", "Outfit Vacuum");
var vacuumPower = MakePower(Key(0x805), "oc_VacuumSpell", "Outfit Vacuum",
    "Look at an NPC or mannequin, then cast to copy their outfit into the clipboard.", vacuumEffect);

var cannonEffect = MakePowerEffect(Key(0x806), "oc_CannonEffect", "Outfit Cannon");
var cannonPower = MakePower(Key(0x807), "oc_CannonSpell", "Outfit Cannon",
    "Look at an NPC or mannequin, then cast to apply the clipboard outfit to them.", cannonEffect);

var questLink = new FormLink<ISkyrimMajorRecordGetter>(quest.FormKey);
var powerLink = new FormLink<ISkyrimMajorRecordGetter>(openPower.FormKey);
var vacuumLink = new FormLink<ISkyrimMajorRecordGetter>(vacuumPower.FormKey);
var cannonLink = new FormLink<ISkyrimMajorRecordGetter>(cannonPower.FormKey);

quest.VirtualMachineAdapter = new QuestAdapter { Version = 5, ObjectFormat = 2 };
var questScript = new ScriptEntry
{
    Name = "oc_MainQuest",
    Flags = ScriptEntry.Flag.Local,
    Properties = new Noggog.ExtendedList<ScriptProperty>
    {
        new ScriptObjectProperty { Name = "OpenPower", Flags = ScriptProperty.Flag.Edited, Object = powerLink },
        new ScriptObjectProperty { Name = "VacuumPower", Flags = ScriptProperty.Flag.Edited, Object = vacuumLink },
        new ScriptObjectProperty { Name = "CannonPower", Flags = ScriptProperty.Flag.Edited, Object = cannonLink },
    },
};
quest.VirtualMachineAdapter.Scripts.Add(questScript);
quest.VirtualMachineAdapter.Aliases.Add(new QuestFragmentAlias
{
    Version = 5,
    ObjectFormat = 2,
    Property = new ScriptObjectProperty
    {
        Name = "",
        Alias = 0,
        Flags = ScriptProperty.Flag.Edited,
        Object = questLink,
    },
    Scripts = new Noggog.ExtendedList<ScriptEntry>
    {
        new ScriptEntry
        {
            Name = "oc_PlayerAlias",
            Flags = ScriptEntry.Flag.Local,
            Properties = new Noggog.ExtendedList<ScriptProperty>
            {
                new ScriptObjectProperty { Name = "MainQuest", Flags = ScriptProperty.Flag.Edited, Object = questLink },
            },
        },
    },
});

openEffect.VirtualMachineAdapter = new VirtualMachineAdapter { Version = 5, ObjectFormat = 2 };
openEffect.VirtualMachineAdapter.Scripts.Add(new ScriptEntry
{
    Name = "oc_OpenEffect",
    Flags = ScriptEntry.Flag.Local,
    Properties = new Noggog.ExtendedList<ScriptProperty>
    {
        new ScriptObjectProperty { Name = "MainQuest", Flags = ScriptProperty.Flag.Edited, Object = questLink },
    },
});

vacuumEffect.VirtualMachineAdapter = new VirtualMachineAdapter { Version = 5, ObjectFormat = 2 };
vacuumEffect.VirtualMachineAdapter.Scripts.Add(new ScriptEntry
{
    Name = "oc_VacuumEffect",
    Flags = ScriptEntry.Flag.Local,
    Properties = new Noggog.ExtendedList<ScriptProperty>
    {
        new ScriptObjectProperty { Name = "MainQuest", Flags = ScriptProperty.Flag.Edited, Object = questLink },
    },
});

cannonEffect.VirtualMachineAdapter = new VirtualMachineAdapter { Version = 5, ObjectFormat = 2 };
cannonEffect.VirtualMachineAdapter.Scripts.Add(new ScriptEntry
{
    Name = "oc_CannonEffect",
    Flags = ScriptEntry.Flag.Local,
    Properties = new Noggog.ExtendedList<ScriptProperty>
    {
        new ScriptObjectProperty { Name = "MainQuest", Flags = ScriptProperty.Flag.Edited, Object = questLink },
    },
});

mcm.VirtualMachineAdapter = new QuestAdapter { Version = 5, ObjectFormat = 2 };
mcm.VirtualMachineAdapter.Scripts.Add(new ScriptEntry
{
    Name = "oc_MCM",
    Flags = ScriptEntry.Flag.Local,
    Properties = new Noggog.ExtendedList<ScriptProperty>
    {
        new ScriptStringProperty { Name = "ModName", Flags = ScriptProperty.Flag.Edited, Data = "Outfit Cannon" },
        new ScriptObjectProperty { Name = "MainQuest", Flags = ScriptProperty.Flag.Edited, Object = questLink },
    },
});

mod.Quests.Add(quest);
mod.Quests.Add(mcm);
mod.MagicEffects.Add(openEffect);
mod.MagicEffects.Add(vacuumEffect);
mod.MagicEffects.Add(cannonEffect);
mod.Spells.Add(openPower);
mod.Spells.Add(vacuumPower);
mod.Spells.Add(cannonPower);

mod.ModHeader.Author = "white";
mod.ModHeader.Description = "Outfit Composer: browse armor by slot, live-preview on NPCs, save to NFF chests (optional) or direct assignments.";
mod.ModHeader.MasterReferences.Clear();
mod.ModHeader.MasterReferences.Add(new MasterReference { Master = skyrimKey });
mod.IsSmallMaster = true;

var outputDir = Path.GetDirectoryName(outputPath)!;
Directory.CreateDirectory(outputDir);
mod.WriteToBinary(outputPath, new BinaryWriteParameters
{
    MastersListContent = MastersListContentOption.NoCheck,
});
Console.WriteLine($"Wrote {outputPath}");

var seqDir = Path.Combine(outputDir, "Seq");
Directory.CreateDirectory(seqDir);
var seqPath = Path.Combine(seqDir, "OutfitCannon.seq");
using (var seq = File.Create(seqPath))
using (var writer = new BinaryWriter(seq))
{
    writer.Write(quest.FormKey.ID);
    writer.Write(mcm.FormKey.ID);
}
Console.WriteLine($"Wrote {seqPath}");

using var check = SkyrimMod.CreateFromBinaryOverlay(outputPath, SkyrimRelease.SkyrimSE);
Console.WriteLine($"Flags {check.ModHeader.Flags} light {check.IsSmallMaster}");
foreach (var record in check.EnumerateMajorRecords())
    Console.WriteLine($"  {record.FormKey.ID:X6} {record.EditorID}");

MagicEffect MakePowerEffect(FormKey key, string editorId, string name)
{
    return new MagicEffect(key, SkyrimRelease.SkyrimSE)
    {
        EditorID = editorId,
        Name = name,
        Flags = MagicEffect.Flag.NoMagnitude | MagicEffect.Flag.NoArea | MagicEffect.Flag.HideInUI,
        BaseCost = 0,
        CastType = CastType.FireAndForget,
        TargetType = TargetType.Self,
        CastingSoundLevel = SoundLevel.Normal,
        HitShader = new FormLink<IEffectShaderGetter>(SkyrimForm(0x012FD9)),
        CastingArt = new FormLink<IArtObjectGetter>(SkyrimForm(0x01C859)),
        HitEffectArt = new FormLink<IArtObjectGetter>(SkyrimForm(0x03F1B4)),
        CastingLight = new FormLink<ILightGetter>(SkyrimForm(0x03F1B5)),
        Archetype = new MagicEffectArchetype
        {
            Type = MagicEffectArchetype.TypeEnum.Script,
            ActorValue = ActorValue.None,
        },
        Sounds = new Noggog.ExtendedList<MagicEffectSound>
        {
            new() { Type = MagicEffect.SoundType.Charge, Sound = new FormLink<ISoundDescriptorGetter>(SkyrimForm(0x056622)) },
            new() { Type = MagicEffect.SoundType.Release, Sound = new FormLink<ISoundDescriptorGetter>(SkyrimForm(0x03F361)) },
        },
    };
}

Spell MakePower(FormKey key, string editorId, string name, string description, MagicEffect fx)
{
    var sp = new Spell(key, SkyrimRelease.SkyrimSE)
    {
        EditorID = editorId,
        Name = name,
        Description = description,
        Type = SpellType.LesserPower,
        CastType = CastType.FireAndForget,
        TargetType = TargetType.Self,
        ChargeTime = 1,
    };
    // Duration 0 so a cast isn't written into the save and re-fired on load.
    sp.Effects.Add(new Effect
    {
        BaseEffect = fx.ToNullableLink(),
        Data = new EffectData { Magnitude = 0, Area = 0, Duration = 0 },
    });
    return sp;
}

// Target-actor utility spells (magic menu). Range is in feet — far past crosshair/power range.
MagicEffect MakeTargetEffect(FormKey key, string editorId, string name)
{
    return new MagicEffect(key, SkyrimRelease.SkyrimSE)
    {
        EditorID = editorId,
        Name = name,
        Flags = MagicEffect.Flag.NoMagnitude | MagicEffect.Flag.NoArea | MagicEffect.Flag.HideInUI |
                MagicEffect.Flag.Painless,
        BaseCost = 0,
        MagicSkill = ActorValue.Alteration,
        CastType = CastType.FireAndForget,
        TargetType = TargetType.TargetActor,
        CastingSoundLevel = SoundLevel.Normal,
        HitShader = new FormLink<IEffectShaderGetter>(SkyrimForm(0x012FD9)),
        CastingArt = new FormLink<IArtObjectGetter>(SkyrimForm(0x01C859)),
        HitEffectArt = new FormLink<IArtObjectGetter>(SkyrimForm(0x03F1B4)),
        CastingLight = new FormLink<ILightGetter>(SkyrimForm(0x03F1B5)),
        Archetype = new MagicEffectArchetype
        {
            Type = MagicEffectArchetype.TypeEnum.Script,
            ActorValue = ActorValue.None,
        },
        Sounds = new Noggog.ExtendedList<MagicEffectSound>
        {
            new() { Type = MagicEffect.SoundType.Charge, Sound = new FormLink<ISoundDescriptorGetter>(SkyrimForm(0x056622)) },
            new() { Type = MagicEffect.SoundType.Release, Sound = new FormLink<ISoundDescriptorGetter>(SkyrimForm(0x03F361)) },
        },
    };
}

Spell MakeTargetSpell(FormKey key, string editorId, string name, string description, MagicEffect fx)
{
    var sp = new Spell(key, SkyrimRelease.SkyrimSE)
    {
        EditorID = editorId,
        Name = name,
        Description = description,
        Type = SpellType.Spell,
        CastType = CastType.FireAndForget,
        TargetType = TargetType.TargetActor,
        ChargeTime = 0.5f,
        Range = 100f,
        BaseCost = 0,
        Flags = SpellDataFlag.ManualCostCalc | SpellDataFlag.NoAbsorbOrReflect |
                SpellDataFlag.NoDualCastModification,
        EquipmentType = new FormLinkNullable<IEquipTypeGetter>(SkyrimForm(0x013F44)), // EitherHand
    };
    // Instant: timed script effects re-fire OnEffectStart when a save restores them.
    sp.Effects.Add(new Effect
    {
        BaseEffect = fx.ToNullableLink(),
        Data = new EffectData { Magnitude = 0, Area = 0, Duration = 0 },
    });
    return sp;
}
