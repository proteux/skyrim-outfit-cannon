using System.Buffers.Binary;
using Mutagen.Bethesda;
using Mutagen.Bethesda.Plugins;
using Mutagen.Bethesda.Plugins.Binary.Parameters;
using Mutagen.Bethesda.Plugins.Records;
using Mutagen.Bethesda.Skyrim;

// PluginGen --scrub-pex <files>: hide the Windows username and PC name PapyrusCompiler writes into every .pex.
// PluginGen --check-pex <files>: fail if any file has not been scrubbed.
if (args.Length > 0 && args[0] is "--scrub-pex" or "--check-pex")
    return ScrubPex(args[1..], checkOnly: args[0] == "--check-pex");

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

// Self spells (magic menu): cast anytime, scripts resolve via crosshair / mannequin activate trig.
// TargetActor was tried for range but cannot lock house-mannequin triggers (non-actors), so casts never fired.
var openEffect = MakeSelfEffect(Key(0x801), "oc_OpenEffect", "Outfit Editor");
var openPower = MakeSelfSpell(Key(0x802), "oc_OpenSpell", "Outfit Editor",
    "Look at an NPC or mannequin, then cast to open the Outfit Composer on them.", openEffect);

var mcm = new Quest(Key(0x803), SkyrimRelease.SkyrimSE)
{
    EditorID = "oc_MCM",
    Name = "Outfit Cannon",
    Flags = Quest.Flag.StartGameEnabled,
    Priority = 30,
};

var vacuumEffect = MakeSelfEffect(Key(0x804), "oc_VacuumEffect", "Outfit Vacuum");
var vacuumPower = MakeSelfSpell(Key(0x805), "oc_VacuumSpell", "Outfit Vacuum",
    "Look at an NPC or mannequin, then cast to copy their outfit into the clipboard.", vacuumEffect);

var cannonEffect = MakeSelfEffect(Key(0x806), "oc_CannonEffect", "Outfit Cannon");
var cannonPower = MakeSelfSpell(Key(0x807), "oc_CannonSpell", "Outfit Cannon",
    "Look at an NPC or mannequin, then cast to apply the clipboard outfit to them.", cannonEffect);

// Shown by oc_MainQuest.ConfirmChestReplace, which looks it up by this ID. %.0f is the item count.
var confirmChest = new Message(Key(0x808), SkyrimRelease.SkyrimSE)
{
    EditorID = "oc_ConfirmChestReplace",
    Name = "Outfit Cannon",
    Description = "This follower's Normal outfit chest has %.0f other item(s). Keep a Copy moves them to your inventory. Destroy deletes them permanently.",
    Flags = Message.Flag.MessageBox,
};
confirmChest.MenuButtons.Add(new MessageButton { Text = "Keep a Copy" });
confirmChest.MenuButtons.Add(new MessageButton { Text = "Destroy" });
confirmChest.MenuButtons.Add(new MessageButton { Text = "Cancel" });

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
mod.Messages.Add(confirmChest);

mod.ModHeader.Author = "proteux";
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
return 0;

// Header: magic u32, version u8 u8, game u16, time u64, then source, user and machine as u16 length + bytes (big-endian).
// Overwrites user and machine in place, so the file size and everything after them stay the same.
static int ScrubPex(string[] files, bool checkOnly)
{
    if (files.Length == 0)
    {
        Console.Error.WriteLine("No .pex files given");
        return 1;
    }
    foreach (var file in files)
    {
        var bytes = File.ReadAllBytes(file);
        if (bytes.Length < 18 || BinaryPrimitives.ReadUInt32BigEndian(bytes) != 0xFA57C0DE)
        {
            Console.Error.WriteLine($"Not a Skyrim .pex: {file}");
            return 1;
        }
        var pos = 16;
        Span<byte> Next()
        {
            var length = BinaryPrimitives.ReadUInt16BigEndian(bytes.AsSpan(pos));
            var text = bytes.AsSpan(pos + 2, length);
            pos += 2 + length;
            return text;
        }
        Next(); // source file name
        for (var i = 0; i < 2; i++)
        {
            var text = Next();
            if (!checkOnly)
                text.Fill((byte)'-');
            else if (text.ContainsAnyExcept((byte)'-'))
            {
                Console.Error.WriteLine($"Username or PC name still in {file}");
                return 1;
            }
        }
        if (!checkOnly)
            File.WriteAllBytes(file, bytes);
    }
    Console.WriteLine($"{(checkOnly ? "Checked" : "Scrubbed")} {files.Length} .pex");
    return 0;
}

MagicEffect MakeSelfEffect(FormKey key, string editorId, string name)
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

Spell MakeSelfSpell(FormKey key, string editorId, string name, string description, MagicEffect fx)
{
    var sp = new Spell(key, SkyrimRelease.SkyrimSE)
    {
        EditorID = editorId,
        Name = name,
        Description = description,
        Type = SpellType.Spell,
        CastType = CastType.FireAndForget,
        TargetType = TargetType.Self,
        ChargeTime = 0.5f,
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
