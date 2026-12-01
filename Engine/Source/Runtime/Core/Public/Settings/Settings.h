#pragma once

#include "Containers/Array.h"
#include "Containers/Map.h"
#include "Containers/StaticArray.h"
#include "CoreTypes.h"
#include "Misc/Check.h"
#include "Misc/CommandLine.h"
#include "Misc/Result.h"
#include "Strings/String.h"
#include "Strings/StringView.h"
#include "Templates/Function.h"
#include "Templates/Optional.h"
#include "Templates/UniquePtr.h"

#include <type_traits>

// Where the value of a setting comes from. Each layer overrides the layers before it
enum class ESettingLayer : uint8
{
    /** The value that the code registers */
    Default,

    /** The project's settings file, kept in version control */
    Project,

    /** The project's settings file for the current platform */
    Platform,

    /** The user's own settings file. Shipping builds do not read it */
    User,

    /** -area.Name=Value arguments */
    CommandLine,

    /** Values typed into the console. They last until the program quits */
    Console,
};

// The kind of value a setting holds
enum class ESettingType : uint8
{
    Bool,
    Int,
    Float,
    Text,
};

// The types a setting can hold
template <typename ValueType>
concept CSettingValue = std::is_same_v<ValueType, bool> || std::is_same_v<ValueType, int32> || std::is_same_v<ValueType, float> || std::is_same_v<ValueType, FString>;

// What a setting is, given when it is registered
struct FSettingDesc final
{
    /** The area, a dot, then the name, such as "r.VSync". Files, the command line and the console use it, so keep it stable */
    FString Name{};

    /** One line for the console and the settings panels */
    FString Description{};

    /** For text: the values allowed, compared without regard to case. Empty allows any text */
    TArray<FString> Options{};

    /** True for a setting that is read once, when it is registered. The console cannot change it, and file changes apply at the next start */
    bool bReadOnly = false;

    /** True for a cheat, such as god mode. Shipping builds keep the default value */
    bool bCheat = false;

    /** Runs after the value changes. It must not register or unregister settings */
    TFunction<void()> OnChanged{};
};

// The state of one setting, for the console and the settings panels
struct FSettingInfo final
{
    /** The name, such as "r.VSync" */
    FString Name;

    /** One line about it */
    FString Description;

    /** The kind of value */
    ESettingType Type = ESettingType::Bool;

    /** For text: the values allowed */
    TArray<FString> Options;

    /** True when the console cannot change it */
    bool bReadOnly = false;

    /** True for a cheat */
    bool bCheat = false;

    /** The value in use, as text */
    FString Value;

    /** The registered default, as text */
    FString DefaultValue;

    /** The layer that the value comes from */
    ESettingLayer Source = ESettingLayer::Default;

    /** What each layer holds for it, indexed by ESettingLayer: the default first, then each layer's text, or nothing where a layer has no value */
    TArray<TOptional<FString>> LayerValues;
};

// A registered setting, for reading its value. Reading is as cheap as reading a member.
// Valid until the setting is unregistered
template <CSettingValue ValueType>
class TSetting final
{
public: // Functions
    /** An empty handle */
    TSetting() = default;

    /** The value in use */
    [[nodiscard]] const ValueType& Get() const
    {
        ENGINE_CHECKF(Value != nullptr, "TSetting::Get was called on an empty handle.");
        return *Value;
    }

    /** True when the handle refers to a setting */
    [[nodiscard]] bool IsValid() const { return Value != nullptr; }

private:
    // Only the settings hand out handles
    friend class MSettings;

    /** A handle to the value that the settings keep up to date */
    explicit TSetting(const ValueType* InValue)
        : Value(InValue)
    {
    }

private: // Variables
    /** The value, owned by the settings */
    const ValueType* Value = nullptr;
};

// Typed settings in layers: the code's defaults, then the project's file, the platform's
// file, the user's file, the command line and the console, each overriding the ones before.
// Code registers a setting and reads it; people change it, in files, on the command line,
// or in the console:
//
//     TSetting<bool> VSync = Settings.Register<bool>({.Name = "r.VSync", .Description = "Wait for the display"}, true);
//     if (VSync.Get()) { ... }
//
// Files are TOML, with the area as the table:
//
//     [r]
//     VSync = false
//
// Values for settings that no code has registered yet are kept, so a setting that registers
// later still gets them. The main thread uses the settings
//
// Owner of:   the settings, their values in each layer, the file of each layer
// Writes:     Register, Unregister, LoadFile, LoadCommandLine, SetValue, ResetValue, MoveValues, SaveFile
// Reads:      FindSetting, GetSettings, HasValues, GetFile
// Events:     FSettingDesc::OnChanged
// Uses:       Core
// Saved:      the layer files, when SaveFile is called
class MSettings final
{
public: // Functions
    /** Empty settings */
    MSettings() = default;

    /** Destructor */
    ~MSettings();

    MSettings(const MSettings&) = delete;
    MSettings& operator=(const MSettings&) = delete;

    /** Adds a setting with its default value and returns a handle to read it. The name must be new and of the form "area.Name" */
    template <CSettingValue ValueType>
    [[nodiscard]] TSetting<ValueType> Register(FSettingDesc Desc, ValueType Default)
    {
        FEntry& Entry = AddEntry(MoveTemp(Desc), GetTypeOf<ValueType>(), ToText(Default));
        return TSetting<ValueType>(&GetStorage<ValueType>(Entry));
    }

    /** Removes the setting Name. Its handles become invalid; its values in the layers are kept */
    void Unregister(FStringView Name);

    /** Replaces the values of Layer with those of the TOML file at Path, and remembers the file for SaveFile. A missing file leaves the layer empty */
    TResult<void> LoadFile(ESettingLayer Layer, FStringView Path);

    /** Writes the values of Layer to the file it was loaded from. Fails when the layer has no file */
    TResult<void> SaveFile(ESettingLayer Layer) const;

    /** Puts the -area.Name=Value arguments of CommandLine into the command-line layer */
    void LoadCommandLine(const FCommandLine& CommandLine);

    /** Sets Name to the value in Text, in Layer. Fails with a reason for an unknown name, a read-only setting, or text that is not a value of its type */
    TResult<void> SetValue(FStringView Name, FStringView Text, ESettingLayer Layer);

    /** Removes the value of Name from Layer, so the layers below decide again */
    void ResetValue(FStringView Name, ESettingLayer Layer);

    /** Moves every value of From into To, for example to keep the console's changes in the user's file */
    void MoveValues(ESettingLayer From, ESettingLayer To);

    /** The setting Name, compared without regard to case, or empty */
    [[nodiscard]] TOptional<FSettingInfo> FindSetting(FStringView Name) const;

    /** Every registered setting, sorted by name */
    [[nodiscard]] TArray<FSettingInfo> GetSettings() const;

    /** True when Layer holds at least one value */
    [[nodiscard]] bool HasValues(ESettingLayer Layer) const;

    /** The file of Layer, or empty when it has none */
    [[nodiscard]] const FString& GetFile(ESettingLayer Layer) const;

    /** The name of Layer for people, such as "Command line" */
    [[nodiscard]] static FStringView GetLayerName(ESettingLayer Layer);

private:
    /** One registered setting */
    struct FEntry final
    {
        /** What the setting is */
        FSettingDesc Desc;

        /** The kind of value */
        ESettingType Type = ESettingType::Bool;

        /** The default, as text */
        FString DefaultText;

        /** The value in use, when it is a bool */
        bool BoolValue = false;

        /** The value in use, when it is a whole number */
        int32 IntValue = 0;

        /** The value in use, when it is a number */
        float FloatValue = 0.0f;

        /** The value in use, when it is text */
        FString TextValue;

        /** The layer the value comes from */
        ESettingLayer Source = ESettingLayer::Default;
    };

    /** A value in a layer */
    struct FLayerValue final
    {
        /** The name as it was written, such as "r.VSync" */
        FString Name;

        /** The value, as text */
        FString Text;
    };

    /** The number of layers */
    static constexpr int32 LayerCount = static_cast<int32>(ESettingLayer::Console) + 1;

    /** Adds the entry of a new setting and gives it its value */
    FEntry& AddEntry(FSettingDesc Desc, ESettingType Type, FString DefaultText);

    /** The entry of Name, compared without regard to case, or null */
    [[nodiscard]] FEntry* FindEntry(FStringView Name);

    /** The entry of Name, compared without regard to case, or null */
    [[nodiscard]] const FEntry* FindEntry(FStringView Name) const;

    /** Gives Entry the value of its highest layer that holds a valid one, and calls its OnChanged when the value changed */
    void Resolve(FEntry& Entry);

    /** Resolves every entry, for example after a layer changed */
    void ResolveAll();

    /** The value in Text as the canonical text of Type: "true", "42", "0.5", or the option as registered. Empty when Text is not such a value */
    [[nodiscard]] static TOptional<FString> Normalize(const FEntry& Entry, FStringView Text);

    /** The state of Entry for people */
    [[nodiscard]] FSettingInfo MakeInfo(const FEntry& Entry) const;

    /** The key of Name in the maps: the name in lower case */
    [[nodiscard]] static FString MakeKey(FStringView Name);

    /** True when Name is of the form "area.Name", with letters, digits and '_' between the dots */
    [[nodiscard]] static bool IsValidName(FStringView Name);

    /** The kind of value of ValueType */
    template <CSettingValue ValueType>
    [[nodiscard]] static constexpr ESettingType GetTypeOf()
    {
        if constexpr (std::is_same_v<ValueType, bool>)
        {
            return ESettingType::Bool;
        }
        else if constexpr (std::is_same_v<ValueType, int32>)
        {
            return ESettingType::Int;
        }
        else if constexpr (std::is_same_v<ValueType, float>)
        {
            return ESettingType::Float;
        }
        else
        {
            return ESettingType::Text;
        }
    }

    /** The value of Entry, as ValueType */
    template <CSettingValue ValueType>
    [[nodiscard]] static const ValueType& GetStorage(const FEntry& Entry)
    {
        if constexpr (std::is_same_v<ValueType, bool>)
        {
            return Entry.BoolValue;
        }
        else if constexpr (std::is_same_v<ValueType, int32>)
        {
            return Entry.IntValue;
        }
        else if constexpr (std::is_same_v<ValueType, float>)
        {
            return Entry.FloatValue;
        }
        else
        {
            return Entry.TextValue;
        }
    }

    /** Value as canonical text */
    [[nodiscard]] static FString ToText(bool Value);

    /** Value as canonical text */
    [[nodiscard]] static FString ToText(int32 Value);

    /** Value as canonical text */
    [[nodiscard]] static FString ToText(float Value);

    /** Value as canonical text */
    [[nodiscard]] static FString ToText(const FString& Value);

private: // Variables
    /** The registered settings, by key */
    TMap<FString, TUniquePtr<FEntry>> Entries;

    /** The values of each layer, by key. Values of settings not registered yet are kept */
    TStaticArray<TMap<FString, FLayerValue>, LayerCount> Layers;

    /** The file of each layer, or empty */
    TStaticArray<FString, LayerCount> Files;
};
