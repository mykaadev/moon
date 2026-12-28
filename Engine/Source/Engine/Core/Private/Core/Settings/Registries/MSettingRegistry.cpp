#include "Core/Settings/Registries/MSettingRegistry.h"

#include "Core/FileSystem/Libraries/LFileSystemLibrary.h"
#include "Core/FileSystem/Libraries/LPathLibrary.h"
#include "Core/Logging/Libraries/LLogLibrary.h"
#include "Core/Math/Libraries/LMathLibrary.h"
#include "Core/Strings/Libraries/LCharLibrary.h"
#include "Core/Toml/Libraries/LTomlWriterLibrary.h"
#include "Core/Toml/Types/FTomlNode.h"

static constexpr FLogCategory LogSettings = FLogCategory("Settings");

MSettingRegistry::~MSettingRegistry() = default;

void MSettingRegistry::Unregister(FStringView Name)
{
    const FEntry* const Entry = FindEntry(Name);
    ENGINE_CHECKF(Entry == nullptr || Entry->Property == nullptr, "{} is a member of a settings struct, which keeps its settings.", Name);
    Entries.Remove(MakeKey(Name));
}

void MSettingRegistry::AddOnStructChanged(const void* Owner, TFunction<void(const FStructInfo&)> OnChanged)
{
    ENGINE_CHECKF(Owner != nullptr, "A settings struct listener needs an owner.");
    FStructListener Listener;
    Listener.Owner = Owner;
    Listener.OnChanged = MoveTemp(OnChanged);
    StructListeners.Add(MoveTemp(Listener));
}

void MSettingRegistry::RemoveOnStructChanged(const void* Owner)
{
    // While listeners run, a removed one is only cleared, so the running loop keeps its indices
    for (FStructListener& Listener : StructListeners)
    {
        if (Listener.Owner == Owner)
        {
            Listener.Owner = nullptr;
        }
    }
    if (NotifyDepth == 0)
    {
        RemoveClearedListeners();
    }
}

void MSettingRegistry::RemoveClearedListeners()
{
    StructListeners.RemoveAll([](const FStructListener& Listener)
    {
        return Listener.Owner == nullptr;
    });
}

TResult<void> MSettingRegistry::LoadFile(ESettingLayer Layer, FStringView Path)
{
    ENGINE_CHECKF(Layer != ESettingLayer::Default, "The default layer comes from the code, not from a file.");
    const int32 Index = static_cast<int32>(Layer);
    Files[Index] = FString(Path);
    FileTexts[Index].Reset();
    LoadErrors[Index].Clear();
    Layers[Index].Clear();
    ReadChangedFile(Layer);
    return LoadErrors[Index].IsEmpty() ? TResult<void>() : MakeError("{}", LoadErrors[Index]);
}

void MSettingRegistry::ReadChangedFile(ESettingLayer Layer)
{
    const int32 Index = static_cast<int32>(Layer);
    const FString& File = Files[Index];
    if (File.IsEmpty())
    {
        return;
    }

    // A missing file is an empty one
    const TResult<FString> Text = LFileSystemLibrary::IsFile(File) ? LFileSystemLibrary::ReadTextFile(File) : TResult<FString>(FString());
    if (Text.IsError())
    {
        LoadErrors[Index] = Text.GetError().Message;
        return;
    }
    if (FileTexts[Index] == *Text && LoadErrors[Index].IsEmpty())
    {
        return;
    }
    FileTexts[Index] = *Text;

    const TResult<FTomlNode> Parsed = FTomlNode::Parse(*Text, File);
    if (Parsed.IsError())
    {
        LoadErrors[Index] = Parsed.GetError().Message;
        return;
    }
    LoadErrors[Index].Clear();
    Layers[Index].Clear();
    for (FLayerValue& Value : ReadTable(Parsed.GetValue(), "", File))
    {
        FString Key = MakeKey(Value.Name);
        Layers[Index].Add(MoveTemp(Key), MoveTemp(Value));
    }

    // Values that do not fit their setting are reported here, once
    for (const auto& [Key, Value] : Layers[Index])
    {
        if (const FEntry* const Entry = FindEntry(Value.Name); Entry != nullptr && !Normalize(*Entry, Value.Text).IsSet())
        {
            LLogLibrary::Warning(LogSettings, "{}: '{}' is not a valid value for {}. It is ignored.", File, Value.Text, Entry->Desc.Name);
        }
    }
    ResolveAll();
}

TResult<void> MSettingRegistry::SaveFile(ESettingLayer Layer) const
{
    const int32 Index = static_cast<int32>(Layer);
    if (Files[Index].IsEmpty())
    {
        return MakeError("The {} layer has no settings file.", GetLayerName(Layer));
    }

    // The layer lacks the values of a file that was not read, so writing or deleting the file would lose them
    if (!LoadErrors[Index].IsEmpty())
    {
        return MakeError("{} The {} settings are not saved until you correct that file.", LoadErrors[Index], GetLayerName(Layer));
    }

    // A layer without values needs no file
    if (Layers[Index].IsEmpty())
    {
        if (LFileSystemLibrary::Exists(Files[Index]))
        {
            ENGINE_RETURN_IF_ERROR(LFileSystemLibrary::DeleteFile(Files[Index]));
        }
        FileTexts[Index] = FString();
        return {};
    }

    // Sorted by name
    TArray<FLayerValue> Values;
    for (const auto& [Key, Value] : Layers[Index])
    {
        Values.Add(Value);
    }
    Values.Sort([](const FLayerValue& Left, const FLayerValue& Right)
    {
        return Left.Name.ToLower() < Right.Name.ToLower();
    });

    // One table for each area, where its first setting is: editor.ContentBrowser.Tiles stands between two settings of [editor]
    TArray<FString> Areas;
    TArray<FString> Tables;
    for (const FLayerValue& Value : Values)
    {
        const int32 Dot = Value.Name.FindLast(".");
        const FStringView Area = Value.Name.View().Left(Dot);
        int32 Table = Areas.IndexOfByPredicate([Area](const FString& Each)
        {
            return Each.Equals(Area, ECaseSensitivity::Insensitive);
        });
        if (Table == IndexNone)
        {
            Table = Areas.Num();
            Areas.Add(FString(Area));
            Tables.Add(FString::Format("\n[{}]\n", Area));
        }

        // The type of the registered setting decides how the value is written; text is the fallback
        const FEntry* const Entry = FindEntry(Value.Name);
        Tables[Table] += FString::Format("{} = {}\n", Value.Name.RightChop(Dot + 1),
            ToTomlValue(Entry != nullptr ? Entry->Type : ESettingType::Text, Value.Text));
    }
    const FString Text = FString::Format("# Settings of the {} layer. Each table is an area: [r] VSync = false sets r.VSync\n{}", GetLayerName(Layer),
        FString::Join(Tables, ""));

    ENGINE_RETURN_IF_ERROR(LFileSystemLibrary::WriteTextFile(Files[Index], Text));
    FileTexts[Index] = Text;
    return {};
}

void MSettingRegistry::LoadCommandLine(const FCommandLine& CommandLine)
{
    TMap<FString, FLayerValue>& Values = Layers[static_cast<int32>(ESettingLayer::CommandLine)];
    Values.Clear();
    for (const FString& Name : CommandLine.GetNames())
    {
        // Other arguments, such as -ExitAfterFrames, have no dot
        if (!Name.Contains("."))
        {
            continue;
        }
        if (!IsValidName(Name))
        {
            LLogLibrary::Warning(LogSettings, "-{} is not a setting of the form -area.Name=Value. It is ignored.", Name);
            continue;
        }

        // -r.VSync alone means true
        const FString Value = CommandLine.GetValue(Name).Get(FString("true"));
        Values.Add(MakeKey(Name), FLayerValue(Name, Value));
        if (const FEntry* const Entry = FindEntry(Name); Entry != nullptr && !Normalize(*Entry, Value).IsSet())
        {
            LLogLibrary::Warning(LogSettings, "-{}: '{}' is not a valid value. It is ignored.", Name, Value);
        }
    }
    ResolveAll();
}

TResult<void> MSettingRegistry::CheckValue(FStringView Name, FStringView Text) const
{
    const FEntry* const Entry = FindEntry(Name);
    if (Entry == nullptr)
    {
        return MakeError("There is no setting named '{}'.", Name);
    }
    if (!Normalize(*Entry, Text.TrimStartAndEnd()).IsSet())
    {
        switch (Entry->Type)
        {
        case ESettingType::Bool:  return MakeError("{} takes true or false, not '{}'.", Entry->Desc.Name, Text);
        case ESettingType::Int:   return MakeError("{} takes a whole number{}, not '{}'.", Entry->Desc.Name, GetRangeText(*Entry), Text);
        case ESettingType::Float: return MakeError("{} takes a number{}, not '{}'.", Entry->Desc.Name, GetRangeText(*Entry), Text);
        case ESettingType::Text:  return MakeError("{} takes one of {}, not '{}'.", Entry->Desc.Name, FString::Join(Entry->Desc.Options, ", "), Text);
        }
    }
    return {};
}

TResult<void> MSettingRegistry::SetValue(FStringView Name, FStringView Text, ESettingLayer Layer)
{
    ENGINE_CHECKF(Layer != ESettingLayer::Default, "The default layer comes from the code.");
    FEntry* const Entry = FindEntry(Name);
    if (Entry == nullptr)
    {
        return MakeError("There is no setting named '{}'.", Name);
    }
    if (Entry->Desc.bReadOnly)
    {
        return MakeError("{} is read at start. Set it in a settings file or on the command line, and start again.", Entry->Desc.Name);
    }
#if ENGINE_BUILD_SHIPPING
    if (Entry->Desc.bCheat)
    {
        return MakeError("{} is a cheat, and Shipping builds have no cheats.", Entry->Desc.Name);
    }
#endif
    ENGINE_RETURN_IF_ERROR(CheckValue(Name, Text));
    const TOptional<FString> Value = Normalize(*Entry, Text.TrimStartAndEnd());
    Layers[static_cast<int32>(Layer)].Add(MakeKey(Name), FLayerValue(Entry->Desc.Name, Value.GetValue()));
    Resolve(*Entry);
    return {};
}

void MSettingRegistry::ResetValue(FStringView Name, ESettingLayer Layer)
{
    Layers[static_cast<int32>(Layer)].Remove(MakeKey(Name));
    if (FEntry* const Entry = FindEntry(Name); Entry != nullptr && !Entry->Desc.bReadOnly)
    {
        Resolve(*Entry);
    }
}

TResult<void> MSettingRegistry::SetAndSave(FStringView Name, FStringView Text, ESettingLayer Layer)
{
    ReadChangedFile(Layer);
    ENGINE_RETURN_IF_ERROR(SetValue(Name, Text, Layer));

    // Automated runs have no user file, and keep the change for this run only
    return GetFile(Layer).IsEmpty() ? TResult<void>() : SaveFile(Layer);
}

TResult<void> MSettingRegistry::ResetAndSave(FStringView Name, ESettingLayer Layer)
{
    ReadChangedFile(Layer);
    ResetValue(Name, Layer);
    return GetFile(Layer).IsEmpty() ? TResult<void>() : SaveFile(Layer);
}

void MSettingRegistry::MoveValues(ESettingLayer From, ESettingLayer To)
{
    ReadChangedFile(To);
    TMap<FString, FLayerValue>& Source = Layers[static_cast<int32>(From)];
    for (const auto& [Key, Value] : Source)
    {
        Layers[static_cast<int32>(To)].Add(Key, Value);
    }
    Source.Clear();
    ResolveAll();
}

TOptional<FSettingInfo> MSettingRegistry::FindSetting(FStringView Name) const
{
    const FEntry* const Entry = FindEntry(Name);
    if (Entry == nullptr)
    {
        return {};
    }
    return MakeInfo(*Entry);
}

TArray<FSettingInfo> MSettingRegistry::GetSettings() const
{
    TArray<FSettingInfo> Infos;
    for (const auto& [Key, Entry] : Entries)
    {
        Infos.Add(MakeInfo(*Entry));
    }
    Infos.Sort([](const FSettingInfo& Left, const FSettingInfo& Right)
    {
        return Left.Name.ToLower() < Right.Name.ToLower();
    });
    return Infos;
}

bool MSettingRegistry::HasValues(ESettingLayer Layer) const
{
    return !Layers[static_cast<int32>(Layer)].IsEmpty();
}

const FString& MSettingRegistry::GetFile(ESettingLayer Layer) const
{
    return Files[static_cast<int32>(Layer)];
}

FStringView MSettingRegistry::GetLayerName(ESettingLayer Layer)
{
    switch (Layer)
    {
    case ESettingLayer::Default:     return "Default";
    case ESettingLayer::Project:     return "Project";
    case ESettingLayer::Platform:    return "Platform";
    case ESettingLayer::User:        return "User";
    case ESettingLayer::CommandLine: return "Command line";
    case ESettingLayer::Console:     return "Console";
    }
    return "Default";
}

MSettingRegistry::FEntry& MSettingRegistry::AddEntry(FSettingDesc Desc, ESettingType Type, FString DefaultText, const FPropertyInfo* Property, void* Field)
{
    ENGINE_CHECKF(IsValidName(Desc.Name), "'{}' is not a setting name. Use the form area.Name, such as r.VSync.", Desc.Name);
    const FString Key = MakeKey(Desc.Name);
    ENGINE_CHECKF(Entries.Find(Key) == nullptr, "A setting named '{}' is already registered.", Desc.Name);

    // One section shows in one place: its settings are all preferences, or none are
    for (const auto& [OtherKey, Other] : Entries)
    {
        ENGINE_CHECKF(Desc.Section.IsEmpty() || Other->Desc.Section != Desc.Section || Other->Desc.bPreference == Desc.bPreference,
            "{} and {} share the section '{}', but only one is a preference.", Desc.Name, Other->Desc.Name, Desc.Section);
    }

    TUniquePtr<FEntry> NewEntry = MakeUnique<FEntry>();
    NewEntry->Desc = MoveTemp(Desc);
    NewEntry->Type = Type;
    NewEntry->Order = Registered++;
    NewEntry->DefaultText = MoveTemp(DefaultText);
    NewEntry->Property = Property;
    NewEntry->Field = Field;
    ENGINE_CHECKF(Normalize(*NewEntry, NewEntry->DefaultText).IsSet(), "The default of {} is not one of its options, or is outside its ClampMin and ClampMax.", NewEntry->Desc.Name);
    FEntry& Entry = *Entries.Add(Key, MoveTemp(NewEntry));

    // Values that were loaded before the setting existed are checked now, once
    for (int32 Index = 1; Index < LayerCount; ++Index)
    {
        if (const FLayerValue* const Value = Layers[Index].Find(Key); Value != nullptr && !Normalize(Entry, Value->Text).IsSet())
        {
            LLogLibrary::Warning(LogSettings, "'{}' in the {} layer is not a valid value for {}. It is ignored.", Value->Text, GetLayerName(static_cast<ESettingLayer>(Index)), Entry.Desc.Name);
        }
    }

    // The first value is not a change, so OnChanged does not run
    TFunction<void()> OnChanged = MoveTemp(Entry.Desc.OnChanged);
    Resolve(Entry);
    Entry.Desc.OnChanged = MoveTemp(OnChanged);
    return Entry;
}

void MSettingRegistry::AddStruct(const FStructInfo& Struct, FStringView Prefix, FStringView Section, TUniquePtr<FStructEntry> Entry)
{
    ENGINE_CHECKF(!Struct.Name.IsEmpty(), "A settings struct needs reflection.");
    for (const TUniquePtr<FStructEntry>& Existing : Structs)
    {
        ENGINE_CHECKF(Existing->Struct != &Struct, "The settings struct {} is already registered.", Struct.Name);
    }
    Entry->Struct = &Struct;
    void* const Values = Entry->Values;
    Structs.Add(MoveTemp(Entry));

    for (const FPropertyInfo& Property : Struct.Properties)
    {
        if (!Property.bSetting)
        {
            continue;
        }
        ENGINE_CHECKF(!Property.Tooltip.IsEmpty(), "{}.{} is a Setting without a Tooltip, which the console and the panels show.", Struct.Name, Property.Name);
        void* const Field = Property.GetAddress(Values);
        FSettingDesc Setting;
        Setting.Name = FString::Format("{}.{}", Prefix, GetSettingName(Property));
        Setting.Description = Property.Tooltip;
        Setting.Section = FString(Section);
        Setting.Min = Property.ClampMin;
        Setting.Max = Property.ClampMax;
        Setting.Units = FString(Property.Units);
        Setting.bAdvanced = Property.bAdvanced;
        Setting.bReadOnly = Property.bReadAtStart;
        Setting.bCheat = Property.bCheat;
        Setting.bPreference = Property.bPreference;
        Setting.OnChanged = [this, &Struct]()
        {
            NotifyStructChanged(Struct);
        };
        ESettingType Type = ESettingType::Text;
        FString DefaultText;
        switch (Property.Type)
        {
        case EPropertyType::Bool:
            Type = ESettingType::Bool;
            DefaultText = ToText(Property.GetValue<bool>(Values));
            break;
        case EPropertyType::Int32:
            Type = ESettingType::Int;
            DefaultText = ToText(Property.GetValue<int32>(Values));
            break;
        case EPropertyType::Float:
            Type = ESettingType::Float;
            DefaultText = ToText(Property.GetValue<float>(Values));
            break;
        case EPropertyType::String:
            DefaultText = Property.GetValue<FString>(Values);
            break;
        case EPropertyType::Enum:
        {
            const int32 Index = Property.Enum->Find(Property.Enum->GetValue(Field));
            ENGINE_CHECKF(Index != IndexNone, "The default of {}.{} is not one of its enum's names.", Struct.Name, Property.Name);
            Setting.Options = Property.Enum->Names;
            DefaultText = Property.Enum->Names[Index];
            break;
        }
        default:
            ENGINE_CHECKF(false, "{}.{} is a Setting, but a setting holds a bool, an int32, a float, an FString or an enum.", Struct.Name, Property.Name);
        }
        AddEntry(MoveTemp(Setting), Type, MoveTemp(DefaultText), &Property, Field);
    }
}

FStringView MSettingRegistry::GetSettingName(const FPropertyInfo& Property)
{
    // A bool's b prefix stays out of the name, so bVSync is the setting r.VSync
    const FStringView Name = Property.Name;
    const bool bPrefixed = Property.Type == EPropertyType::Bool && Name.Len() > 1 && Name[0] == 'b' && LCharLibrary::IsUpper(Name[1]);
    return bPrefixed ? Name.Mid(1) : Name;
}

const void* MSettingRegistry::GetStructValues(const FStructInfo& Struct) const
{
    for (const TUniquePtr<FStructEntry>& Entry : Structs)
    {
        if (Entry->Struct == &Struct)
        {
            return Entry->Values;
        }
    }
    ENGINE_CHECKF(false, "The settings struct {} is not registered. Register it in the module's Register.", Struct.Name);
    return nullptr;
}

void MSettingRegistry::NotifyStructChanged(const FStructInfo& Struct)
{
    // Listeners added while this runs wait for the next change; removed ones are skipped
    ++NotifyDepth;
    const int32 Count = StructListeners.Num();
    for (int32 Index = 0; Index < Count; ++Index)
    {
        if (StructListeners[Index].Owner != nullptr)
        {
            // A copy, since a listener that adds one may move the array
            const TFunction<void(const FStructInfo&)> OnChanged = StructListeners[Index].OnChanged;
            OnChanged(Struct);
        }
    }
    if (--NotifyDepth == 0)
    {
        RemoveClearedListeners();
    }
}

void MSettingRegistry::WriteField(const FEntry& Entry)
{
    switch (Entry.Property->Type)
    {
    case EPropertyType::Bool:   *static_cast<bool*>(Entry.Field) = Entry.BoolValue; break;
    case EPropertyType::Int32:  *static_cast<int32*>(Entry.Field) = Entry.IntValue; break;
    case EPropertyType::Float:  *static_cast<float*>(Entry.Field) = Entry.FloatValue; break;
    case EPropertyType::String: *static_cast<FString*>(Entry.Field) = Entry.TextValue; break;
    case EPropertyType::Enum:
    {
        const FEnumInfo& Enum = *Entry.Property->Enum;
        Enum.SetValue(Entry.Field, Enum.Values[Enum.FindName(Entry.TextValue)]);
        break;
    }
    default: break;
    }
}

MSettingRegistry::FEntry* MSettingRegistry::FindEntry(FStringView Name)
{
    TUniquePtr<FEntry>* const Entry = Entries.Find(MakeKey(Name));
    return Entry != nullptr ? Entry->Get() : nullptr;
}

const MSettingRegistry::FEntry* MSettingRegistry::FindEntry(FStringView Name) const
{
    const TUniquePtr<FEntry>* const Entry = Entries.Find(MakeKey(Name));
    return Entry != nullptr ? Entry->Get() : nullptr;
}

void MSettingRegistry::Resolve(FEntry& Entry)
{
    const FString Key = MakeKey(Entry.Desc.Name);
    FString Text = Entry.DefaultText;
    ESettingLayer Source = ESettingLayer::Default;

    // Shipping builds keep cheats at their default
    bool bUseLayers = true;
#if ENGINE_BUILD_SHIPPING
    bUseLayers = !Entry.Desc.bCheat;
#endif
    for (int32 Index = LayerCount - 1; Index > 0 && bUseLayers; --Index)
    {
        const FLayerValue* const Value = Layers[Index].Find(Key);
        if (Value == nullptr)
        {
            continue;
        }
        if (const TOptional<FString> Normalized = Normalize(Entry, Value->Text))
        {
            Text = Normalized.GetValue();
            Source = static_cast<ESettingLayer>(Index);
            break;
        }
    }

    const FString Previous = MakeInfo(Entry).Value;
    Entry.Source = Source;
    switch (Entry.Type)
    {
    case ESettingType::Bool:
        Entry.BoolValue = Text == "true";
        break;
    case ESettingType::Int:
        Entry.IntValue = Text.ToInt32().Get(0);
        break;
    case ESettingType::Float:
        Entry.FloatValue = Text.ToFloat().Get(0.0f);
        break;
    case ESettingType::Text:
        Entry.TextValue = Text;
        break;
    }
    if (Entry.Field != nullptr)
    {
        WriteField(Entry);
    }
    if (Previous != Text && Entry.Desc.OnChanged)
    {
        Entry.Desc.OnChanged();
    }
}

void MSettingRegistry::ResolveAll()
{
    // A read-only setting keeps the value it had when it was registered
    for (auto& [Key, Entry] : Entries)
    {
        if (!Entry->Desc.bReadOnly)
        {
            Resolve(*Entry);
        }
    }
}

TOptional<FString> MSettingRegistry::Normalize(const FEntry& Entry, FStringView Text)
{
    switch (Entry.Type)
    {
    case ESettingType::Bool:
        if (const TOptional<bool> Value = Text.ToBool())
        {
            return ToText(*Value);
        }
        return {};
    case ESettingType::Int:
        if (const TOptional<int32> Value = Text.ToInt32(); Value && IsInRange(Entry, *Value))
        {
            return ToText(*Value);
        }
        return {};
    case ESettingType::Float:
        if (const TOptional<float> Value = Text.ToFloat(); Value && LMathLibrary::IsFinite(*Value) && IsInRange(Entry, *Value))
        {
            return ToText(*Value);
        }
        return {};
    case ESettingType::Text:
    {
        if (Entry.Desc.Options.IsEmpty())
        {
            return FString(Text);
        }
        for (const FString& Option : Entry.Desc.Options)
        {
            if (Option.Equals(Text, ECaseSensitivity::Insensitive))
            {
                return Option;
            }
        }
        return {};
    }
    }
    return {};
}

bool MSettingRegistry::IsInRange(const FEntry& Entry, double Value)
{
    const TOptional<float>& Min = Entry.Desc.Min;
    const TOptional<float>& Max = Entry.Desc.Max;
    return (!Min.IsSet() || Value >= *Min) && (!Max.IsSet() || Value <= *Max);
}

FString MSettingRegistry::GetRangeText(const FEntry& Entry)
{
    const TOptional<float>& Min = Entry.Desc.Min;
    const TOptional<float>& Max = Entry.Desc.Max;
    if (Min.IsSet() && Max.IsSet())
    {
        return FString::Format(" from {} to {}", *Min, *Max);
    }
    if (Min.IsSet())
    {
        return FString::Format(" of at least {}", *Min);
    }
    return Max.IsSet() ? FString::Format(" of at most {}", *Max) : FString();
}

TArray<MSettingRegistry::FLayerValue> MSettingRegistry::ReadTable(const FTomlNode& Table, FStringView Prefix, FStringView Path)
{
    TArray<FLayerValue> Values;
    for (const FString& Key : Table.GetKeys())
    {
        const FString Name = Prefix.IsEmpty() ? Key : FString::Format("{}.{}", Prefix, Key);
        const FTomlNode Node = Table[Key];
        if (Node.IsTable())
        {
            Values.Append(ReadTable(Node, Name, Path));
            continue;
        }

        // Whole numbers are tried before other numbers, so 2 stays 2 and not 2.0
        TOptional<FString> Text;
        if (const TOptional<bool> Bool = Node.GetBool())
        {
            Text = ToText(*Bool);
        }
        else if (const TOptional<int64> Integer = Node.GetInteger())
        {
            Text = FString::Format("{}", *Integer);
        }
        else if (const TOptional<float> Float = Node.GetFloat())
        {
            Text = ToText(*Float);
        }
        else
        {
            Text = Node.GetString();
        }
        if (!Text.IsSet() || !IsValidName(Name))
        {
            LLogLibrary::Warning(LogSettings, "{}: '{}' is not a setting of the form area.Name with one value. It is ignored.", Path, Name);
            continue;
        }
        Values.Add(FLayerValue(Name, MoveTemp(*Text)));
    }
    return Values;
}

FString MSettingRegistry::ToTomlValue(ESettingType Type, const FString& Text)
{
    switch (Type)
    {
    case ESettingType::Bool:
    case ESettingType::Int:
        return Text;
    case ESettingType::Float:
    {
        const bool bHasPoint = Text.Contains(".") || Text.Contains("e") || Text.Contains("inf") || Text.Contains("nan");
        return bHasPoint ? Text : Text + ".0";
    }
    case ESettingType::Text:
        break;
    }
    return LTomlWriterLibrary::String(Text);
}

FSettingInfo MSettingRegistry::MakeInfo(const FEntry& Entry) const
{
    FSettingInfo Info;
    Info.Name = Entry.Desc.Name;
    Info.Description = Entry.Desc.Description;
    Info.Section = Entry.Desc.Section;
    Info.Type = Entry.Type;
    Info.Options = Entry.Desc.Options;
    Info.Min = Entry.Desc.Min;
    Info.Max = Entry.Desc.Max;
    Info.Units = Entry.Desc.Units;
    Info.Order = Entry.Order;
    Info.bAdvanced = Entry.Desc.bAdvanced;
    Info.bReadOnly = Entry.Desc.bReadOnly;
    Info.bCheat = Entry.Desc.bCheat;
    Info.bPreference = Entry.Desc.bPreference;
    Info.DefaultValue = Entry.DefaultText;
    Info.Source = Entry.Source;
    Info.LayerValues.Add(Entry.DefaultText);
    const FString Key = MakeKey(Entry.Desc.Name);
    for (int32 Layer = 1; Layer < LayerCount; ++Layer)
    {
        const FLayerValue* const Found = Layers[Layer].Find(Key);
        Info.LayerValues.Add(Found != nullptr ? TOptional<FString>(Found->Text) : TOptional<FString>());
    }
    switch (Entry.Type)
    {
    case ESettingType::Bool:  Info.Value = ToText(Entry.BoolValue); break;
    case ESettingType::Int:   Info.Value = ToText(Entry.IntValue); break;
    case ESettingType::Float: Info.Value = ToText(Entry.FloatValue); break;
    case ESettingType::Text:  Info.Value = Entry.TextValue; break;
    }
    return Info;
}

FString MSettingRegistry::MakeKey(FStringView Name)
{
    return FString(Name).ToLower();
}

bool MSettingRegistry::IsValidName(FStringView Name)
{
    bool bHasDot = false;
    bool bSegmentEmpty = true;
    for (const char Character : Name)
    {
        if (Character == '.')
        {
            if (bSegmentEmpty)
            {
                return false;
            }
            bHasDot = true;
            bSegmentEmpty = true;
            continue;
        }
        const bool bAllowed = (Character >= 'a' && Character <= 'z') || (Character >= 'A' && Character <= 'Z') || (Character >= '0' && Character <= '9') || Character == '_';
        if (!bAllowed)
        {
            return false;
        }
        bSegmentEmpty = false;
    }
    return bHasDot && !bSegmentEmpty;
}

FString MSettingRegistry::ToText(bool Value)
{
    return FString(Value ? "true" : "false");
}

FString MSettingRegistry::ToText(int32 Value)
{
    return FString::Format("{}", Value);
}

FString MSettingRegistry::ToText(float Value)
{
    return FString::Format("{}", Value);
}

FString MSettingRegistry::ToText(const FString& Value)
{
    return Value;
}
