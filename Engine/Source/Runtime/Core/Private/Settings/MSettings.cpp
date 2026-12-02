#include "Settings/MSettings.h"

#include "FileSystem/Library/FFileSystem.h"
#include "FileSystem/Library/FPath.h"
#include "Logging/Library/FLog.h"

#include <toml.hpp>

#include <charconv>
#include <cmath>
#include <sstream>
#include <string>

static constexpr FLogCategory LogSettings{"Settings"};

// Reads and writes the TOML of settings files
class FSettingsToml final
{
public: // Functions
    FSettingsToml() = delete;

    /** Text as a TOML basic string, in double quotes */
    [[nodiscard]] static std::string Quote(FStringView Text)
    {
        static constexpr char Hex[] = "0123456789ABCDEF";
        std::string Quoted = "\"";
        for (const char Character : Text)
        {
            const unsigned char Code = static_cast<unsigned char>(Character);
            if (Character == '"' || Character == '\\')
            {
                Quoted += '\\';
                Quoted += Character;
            }
            else if (Code < 0x20 || Code == 0x7F)
            {
                Quoted += "\\u00";
                Quoted += Hex[Code >> 4];
                Quoted += Hex[Code & 0xF];
            }
            else
            {
                Quoted += Character;
            }
        }
        return Quoted + "\"";
    }

    /** The value of a TOML node as setting text, or empty for a node that is not a single value */
    [[nodiscard]] static TOptional<FString> ToText(const toml::node& Node)
    {
        if (const std::optional<bool> Value = Node.value_exact<bool>())
        {
            return FString(*Value ? "true" : "false");
        }
        if (Node.is_integer())
        {
            return FString::Format("{}", Node.as_integer()->get());
        }
        if (Node.is_floating_point())
        {
            return FString::Format("{}", Node.as_floating_point()->get());
        }
        if (const std::optional<std::string> Value = Node.value_exact<std::string>())
        {
            return FString(*Value);
        }
        return {};
    }

    /** One value of a settings file */
    struct FValue final
    {
        /** The full name, such as "r.VSync" */
        FString Name;

        /** The value as setting text, or empty when the entry is not a single value */
        TOptional<FString> Text;
    };

    /** Every value under Table, with the names of the tables before its own: [r] VSync = false is r.VSync */
    static void Flatten(const toml::table& Table, const FString& Prefix, TArray<FValue>& Values)
    {
        for (const auto& [Key, Node] : Table)
        {
            const FString Name = Prefix.IsEmpty() ? FString(std::string(Key.str())) : FString::Format("{}.{}", Prefix, Key.str());
            if (const toml::table* const Inner = Node.as_table())
            {
                Flatten(*Inner, Name, Values);
                continue;
            }
            Values.Add({Name, ToText(Node)});
        }
    }
};

// Reads numbers from text
class FSettingsNumbers final
{
public: // Functions
    FSettingsNumbers() = delete;

    /** Text as a whole number, when all of it is one */
    [[nodiscard]] static TOptional<int32> ParseInt(FStringView Text)
    {
        int32 Value = 0;
        const char* const End = Text.GetData() + Text.Len();
        const std::from_chars_result Result = std::from_chars(Text.GetData(), End, Value);
        if (Result.ec != std::errc() || Result.ptr != End || Text.IsEmpty())
        {
            return {};
        }
        return Value;
    }

    /** Text as a finite number, when all of it is one */
    [[nodiscard]] static TOptional<float> ParseFloat(FStringView Text)
    {
        float Value = 0.0f;
        const char* const End = Text.GetData() + Text.Len();
        const std::from_chars_result Result = std::from_chars(Text.GetData(), End, Value);
        if (Result.ec != std::errc() || Result.ptr != End || Text.IsEmpty() || !std::isfinite(Value))
        {
            return {};
        }
        return Value;
    }
};

MSettings::~MSettings() = default;

void MSettings::Unregister(FStringView Name)
{
    Entries.Remove(MakeKey(Name));
}

TResult<void> MSettings::LoadFile(ESettingLayer Layer, FStringView Path)
{
    ENGINE_CHECKF(Layer != ESettingLayer::Default, "The default layer comes from the code, not from a file.");
    const int32 Index = static_cast<int32>(Layer);
    Files[Index] = FString(Path);
    Layers[Index].Clear();
    if (!FFileSystem::IsFile(Path))
    {
        ResolveAll();
        return {};
    }

    const TResult<FString> Text = FFileSystem::ReadTextFile(Path);
    if (Text.IsError())
    {
        return Text.GetError();
    }
    const toml::parse_result Parsed = toml::parse(Text->ToStdString(), std::string(Path.ToStdView()));
    if (!Parsed)
    {
        return MakeError("{}:{}: {}.", Path, Parsed.error().source().begin.line, Parsed.error().description());
    }

    // Tables are areas: [r] VSync = false is the setting r.VSync
    TArray<FSettingsToml::FValue> Values;
    FSettingsToml::Flatten(Parsed.table(), FString(), Values);
    for (const FSettingsToml::FValue& Value : Values)
    {
        if (!Value.Text.IsSet() || !IsValidName(Value.Name))
        {
            FLog::Warning(LogSettings, "{}: '{}' is not a setting of the form area.Name with one value. It is ignored.", Path, Value.Name);
            continue;
        }
        Layers[Index].Add(MakeKey(Value.Name), FLayerValue{Value.Name, Value.Text.GetValue()});
    }

    // Values that do not fit their setting are reported here, once
    for (const auto& [Key, Value] : Layers[Index])
    {
        if (const FEntry* const Entry = FindEntry(Value.Name); Entry != nullptr && !Normalize(*Entry, Value.Text).IsSet())
        {
            FLog::Warning(LogSettings, "{}: '{}' is not a valid value for {}. It is ignored.", Path, Value.Text, Entry->Desc.Name);
        }
    }
    ResolveAll();
    return {};
}

TResult<void> MSettings::SaveFile(ESettingLayer Layer) const
{
    const int32 Index = static_cast<int32>(Layer);
    if (Files[Index].IsEmpty())
    {
        return MakeError("The {} layer has no settings file.", GetLayerName(Layer));
    }

    // Sorted by name, with one table for each area
    TArray<FLayerValue> Values;
    for (const auto& [Key, Value] : Layers[Index])
    {
        Values.Add(Value);
    }
    Values.Sort([](const FLayerValue& Left, const FLayerValue& Right)
        { return Left.Name.ToLower() < Right.Name.ToLower(); });

    std::ostringstream Stream;
    Stream << "# Settings of the " << std::string(GetLayerName(Layer).ToStdView()) << " layer. Each table is an area: [r] VSync = false sets r.VSync\n";
    FString Area;
    for (const FLayerValue& Value : Values)
    {
        const int32 Dot = Value.Name.FindLast(".");
        const FString ValueArea = Value.Name.Left(Dot);
        if (Area.IsEmpty() || !ValueArea.Equals(Area, ECaseSensitivity::Insensitive))
        {
            Area = ValueArea;
            Stream << "\n[" << Area.ToStdString() << "]\n";
        }
        Stream << Value.Name.RightChop(Dot + 1).ToStdString() << " = ";

        // The type of the registered setting decides how the value is written; text is the fallback
        const FEntry* const Entry = FindEntry(Value.Name);
        const ESettingType Type = Entry != nullptr ? Entry->Type : ESettingType::Text;
        if (Type == ESettingType::Bool || Type == ESettingType::Int)
        {
            Stream << Value.Text.ToStdString();
        }
        else if (Type == ESettingType::Float)
        {
            const bool bHasPoint = Value.Text.Contains(".") || Value.Text.Contains("e") || Value.Text.Contains("inf") || Value.Text.Contains("nan");
            Stream << Value.Text.ToStdString() << (bHasPoint ? "" : ".0");
        }
        else
        {
            Stream << FSettingsToml::Quote(Value.Text);
        }
        Stream << "\n";
    }

    if (const TResult<void> Created = FFileSystem::CreateDirectories(FPath::GetDirectory(Files[Index])); Created.IsError())
    {
        return Created.GetError();
    }
    return FFileSystem::WriteTextFile(Files[Index], FString(Stream.str()));
}

void MSettings::LoadCommandLine(const MCommandLine& CommandLine)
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
            FLog::Warning(LogSettings, "-{} is not a setting of the form -area.Name=Value. It is ignored.", Name);
            continue;
        }

        // -r.VSync alone means true
        const TOptional<FString> Value = CommandLine.GetValue(Name);
        Values.Add(MakeKey(Name), FLayerValue{Name, Value.Get(FString("true"))});
        if (const FEntry* const Entry = FindEntry(Name); Entry != nullptr && !Normalize(*Entry, Value.Get(FString("true"))).IsSet())
        {
            FLog::Warning(LogSettings, "-{}: '{}' is not a valid value. It is ignored.", Name, Value.Get(FString("true")));
        }
    }
    ResolveAll();
}

TResult<void> MSettings::SetValue(FStringView Name, FStringView Text, ESettingLayer Layer)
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
    const TOptional<FString> Value = Normalize(*Entry, FStringView(Text).TrimStartAndEnd());
    if (!Value.IsSet())
    {
        switch (Entry->Type)
        {
        case ESettingType::Bool:  return MakeError("{} takes true or false, not '{}'.", Entry->Desc.Name, Text);
        case ESettingType::Int:   return MakeError("{} takes a whole number, not '{}'.", Entry->Desc.Name, Text);
        case ESettingType::Float: return MakeError("{} takes a number, not '{}'.", Entry->Desc.Name, Text);
        case ESettingType::Text:  return MakeError("{} takes one of {}, not '{}'.", Entry->Desc.Name, FString::Join(Entry->Desc.Options, ", "), Text);
        }
    }
    Layers[static_cast<int32>(Layer)].Add(MakeKey(Name), FLayerValue{Entry->Desc.Name, Value.GetValue()});
    Resolve(*Entry);
    return {};
}

void MSettings::ResetValue(FStringView Name, ESettingLayer Layer)
{
    Layers[static_cast<int32>(Layer)].Remove(MakeKey(Name));
    if (FEntry* const Entry = FindEntry(Name); Entry != nullptr && !Entry->Desc.bReadOnly)
    {
        Resolve(*Entry);
    }
}

void MSettings::MoveValues(ESettingLayer From, ESettingLayer To)
{
    TMap<FString, FLayerValue>& Source = Layers[static_cast<int32>(From)];
    for (const auto& [Key, Value] : Source)
    {
        Layers[static_cast<int32>(To)].Add(Key, Value);
    }
    Source.Clear();
    ResolveAll();
}

TOptional<FSettingInfo> MSettings::FindSetting(FStringView Name) const
{
    const FEntry* const Entry = FindEntry(Name);
    if (Entry == nullptr)
    {
        return {};
    }
    return MakeInfo(*Entry);
}

TArray<FSettingInfo> MSettings::GetSettings() const
{
    TArray<FSettingInfo> Infos;
    for (const auto& [Key, Entry] : Entries)
    {
        Infos.Add(MakeInfo(*Entry));
    }
    Infos.Sort([](const FSettingInfo& Left, const FSettingInfo& Right)
        { return Left.Name.ToLower() < Right.Name.ToLower(); });
    return Infos;
}

bool MSettings::HasValues(ESettingLayer Layer) const
{
    return !Layers[static_cast<int32>(Layer)].IsEmpty();
}

const FString& MSettings::GetFile(ESettingLayer Layer) const
{
    return Files[static_cast<int32>(Layer)];
}

FStringView MSettings::GetLayerName(ESettingLayer Layer)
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

MSettings::FEntry& MSettings::AddEntry(FSettingDesc Desc, ESettingType Type, FString DefaultText)
{
    ENGINE_CHECKF(IsValidName(Desc.Name), "'{}' is not a setting name. Use the form area.Name, such as r.VSync.", Desc.Name);
    const FString Key = MakeKey(Desc.Name);
    ENGINE_CHECKF(Entries.Find(Key) == nullptr, "A setting named '{}' is already registered.", Desc.Name);

    TUniquePtr<FEntry> NewEntry = MakeUnique<FEntry>();
    NewEntry->Desc = MoveTemp(Desc);
    NewEntry->Type = Type;
    NewEntry->DefaultText = MoveTemp(DefaultText);
    ENGINE_CHECKF(Normalize(*NewEntry, NewEntry->DefaultText).IsSet(), "The default of {} is not one of its options.", NewEntry->Desc.Name);
    FEntry& Entry = *Entries.Add(Key, MoveTemp(NewEntry));

    // Values that were loaded before the setting existed are checked now, once
    for (int32 Index = 1; Index < LayerCount; ++Index)
    {
        if (const FLayerValue* const Value = Layers[Index].Find(Key); Value != nullptr && !Normalize(Entry, Value->Text).IsSet())
        {
            FLog::Warning(LogSettings, "'{}' in the {} layer is not a valid value for {}. It is ignored.", Value->Text, GetLayerName(static_cast<ESettingLayer>(Index)), Entry.Desc.Name);
        }
    }

    // The first value is not a change, so OnChanged does not run
    TFunction<void()> OnChanged = MoveTemp(Entry.Desc.OnChanged);
    Resolve(Entry);
    Entry.Desc.OnChanged = MoveTemp(OnChanged);
    return Entry;
}

MSettings::FEntry* MSettings::FindEntry(FStringView Name)
{
    TUniquePtr<FEntry>* const Entry = Entries.Find(MakeKey(Name));
    return Entry != nullptr ? Entry->Get() : nullptr;
}

const MSettings::FEntry* MSettings::FindEntry(FStringView Name) const
{
    const TUniquePtr<FEntry>* const Entry = Entries.Find(MakeKey(Name));
    return Entry != nullptr ? Entry->Get() : nullptr;
}

void MSettings::Resolve(FEntry& Entry)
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
        Entry.IntValue = FSettingsNumbers::ParseInt(Text).Get(0);
        break;
    case ESettingType::Float:
        Entry.FloatValue = FSettingsNumbers::ParseFloat(Text).Get(0.0f);
        break;
    case ESettingType::Text:
        Entry.TextValue = Text;
        break;
    }
    if (Previous != Text && Entry.Desc.OnChanged)
    {
        Entry.Desc.OnChanged();
    }
}

void MSettings::ResolveAll()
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

TOptional<FString> MSettings::Normalize(const FEntry& Entry, FStringView Text)
{
    switch (Entry.Type)
    {
    case ESettingType::Bool:
    {
        static constexpr FStringView TrueWords[] = {"true", "1", "on", "yes"};
        static constexpr FStringView FalseWords[] = {"false", "0", "off", "no"};
        for (const FStringView Word : TrueWords)
        {
            if (Text.Equals(Word, ECaseSensitivity::Insensitive))
            {
                return FString("true");
            }
        }
        for (const FStringView Word : FalseWords)
        {
            if (Text.Equals(Word, ECaseSensitivity::Insensitive))
            {
                return FString("false");
            }
        }
        return {};
    }
    case ESettingType::Int:
    {
        const TOptional<int32> Value = FSettingsNumbers::ParseInt(Text);
        return Value.IsSet() ? TOptional<FString>(ToText(Value.GetValue())) : TOptional<FString>();
    }
    case ESettingType::Float:
    {
        const TOptional<float> Value = FSettingsNumbers::ParseFloat(Text);
        return Value.IsSet() ? TOptional<FString>(ToText(Value.GetValue())) : TOptional<FString>();
    }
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

FSettingInfo MSettings::MakeInfo(const FEntry& Entry) const
{
    FSettingInfo Info;
    Info.Name = Entry.Desc.Name;
    Info.Description = Entry.Desc.Description;
    Info.Type = Entry.Type;
    Info.Options = Entry.Desc.Options;
    Info.bReadOnly = Entry.Desc.bReadOnly;
    Info.bCheat = Entry.Desc.bCheat;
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

FString MSettings::MakeKey(FStringView Name)
{
    return FString(Name).ToLower();
}

bool MSettings::IsValidName(FStringView Name)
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

FString MSettings::ToText(bool Value)
{
    return FString(Value ? "true" : "false");
}

FString MSettings::ToText(int32 Value)
{
    return FString::Format("{}", Value);
}

FString MSettings::ToText(float Value)
{
    return FString::Format("{}", Value);
}

FString MSettings::ToText(const FString& Value)
{
    return Value;
}
