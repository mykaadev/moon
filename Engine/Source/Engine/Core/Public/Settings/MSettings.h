#pragma once

#include "Containers/TArray.h"
#include "Containers/TMap.h"
#include "Containers/TStaticArray.h"
#include "CoreTypes.h"
#include "Misc/Library/FCheck.h"
#include "Misc/MCommandLine.h"
#include "Misc/TResult.h"
#include "Modules/MRegistry.h"
#include "Reflection/Library/FReflection.h"
#include "Settings/SettingsTypes.h"
#include "Settings/TSetting.h"
#include "Strings/FString.h"

class FTomlNode;
#include "Strings/FStringView.h"
#include "Templates/TFunction.h"
#include "Templates/TOptional.h"
#include "Templates/TUniquePtr.h"

#include <type_traits>

// Typed settings in layers: the code's defaults, then the project's file, the platform's
// file, the user's file, the command line and the console, each overriding the ones before.
// Code registers a setting and reads it; people change it, in files, on the command line,
// or in the console:
//
//     FSettingDesc Desc;
//     Desc.Name = "r.VSync";
//     Desc.Description = "Wait for the display";
//     TSetting<bool> VSync = Settings.Register<bool>(Desc, true);
//     if (VSync.Get()) { ... }
//
// Files are TOML, with the area as the table:
//
//     [r]
//     VSync = false
//
// A module keeps its settings in a struct whose members are marked Setting, and registers it;
// its subsystems read the struct in Initialize and again in OnSettingsChanged:
//
//     struct FAudioSettings final
//     {
//         static constexpr FStringView Prefix = "audio";
//         static constexpr FStringView Section = "Audio";
//
//         MPROPERTY(Setting, Tooltip("How loud every sound plays"))
//         float Volume = 1.0f;
//     };
//     Settings.Register<FAudioSettings>();
//     const float Volume = Settings.GetSettings<FAudioSettings>().Volume;
//
// Values for settings that no code has registered yet are kept, so a setting that registers
// later still gets them. A program keeps its settings with its registries, so modules register
// theirs in Register; the program adds its own once the registries froze. The main thread uses
// the settings
class MSettings final : public MRegistry
{
public: // Functions
    /** Empty settings, which take new settings at any time */
    MSettings() { bRegistersAfterFreeze = true; }

    /** Destructor */
    ~MSettings() override;

    MSettings(const MSettings&) = delete;
    MSettings& operator=(const MSettings&) = delete;

    /** Adds a setting with its default value and returns a handle to read it. The name must be new and of the form "area.Name" */
    template <CSettingValue ValueType>
    [[nodiscard]] TSetting<ValueType> Register(FSettingDesc Desc, ValueType Default)
    {
        FEntry& Entry = AddEntry(MoveTemp(Desc), GetTypeOf<ValueType>(), ToText(Default));
        return TSetting<ValueType>(&GetStorage<ValueType>(Entry));
    }

    /** Adds a setting for each member of StructType marked Setting, named StructType::Prefix.Member and shown under
     *  StructType::Section, with the member's default; returns the values, which the settings keep up to date */
    template <typename StructType>
        requires(!CSettingValue<StructType>)
    const StructType& Register()
    {
        TUniquePtr<TStructEntry<StructType>> Entry = MakeUnique<TStructEntry<StructType>>();
        Entry->Values = &Entry->Instance;
        const StructType& Values = Entry->Instance;
        AddStruct(FReflection::GetStruct<StructType>(), StructType::Prefix, StructType::Section, MoveTemp(Entry));
        return Values;
    }

    /** The values of the registered settings struct StructType; a check failure when it is not registered */
    template <typename StructType>
        requires(!CSettingValue<StructType>)
    [[nodiscard]] const StructType& GetSettings() const
    {
        return *static_cast<const StructType*>(GetStructValues(FReflection::GetStruct<StructType>()));
    }

    /** Runs OnChanged with the struct after each change of a setting of a registered settings struct, until
     *  RemoveOnStructChanged(Owner). For the services that own subsystems or are not one; a subsystem uses OnSettingsChanged */
    void AddOnStructChanged(const void* Owner, TFunction<void(const FStructInfo&)> OnChanged);

    /** Stops running what AddOnStructChanged gave for Owner */
    void RemoveOnStructChanged(const void* Owner);

    /** A handle to the registered setting Name, or an empty handle when there is none of ValueType */
    template <CSettingValue ValueType>
    [[nodiscard]] TSetting<ValueType> Find(FStringView Name) const
    {
        const FEntry* const Entry = FindEntry(Name);
        return Entry != nullptr && Entry->Type == GetTypeOf<ValueType>() ? TSetting<ValueType>(&GetStorage<ValueType>(*Entry))
                                                                         : TSetting<ValueType>();
    }

    /** Removes the setting Name. Its handles become invalid; its values in the layers are kept */
    void Unregister(FStringView Name);

    /** Replaces the values of Layer with those of the TOML file at Path, and remembers the file for SaveFile. A missing file leaves the layer empty */
    TResult<void> LoadFile(ESettingLayer Layer, FStringView Path);

    /** Writes the values of Layer to the file it was loaded from. Fails when the layer has no file */
    TResult<void> SaveFile(ESettingLayer Layer) const;

    /** Puts the -area.Name=Value arguments of CommandLine into the command-line layer */
    void LoadCommandLine(const MCommandLine& CommandLine);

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

        /** The type of value */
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

        /** For a member of a settings struct: the member, kept equal to the value; null otherwise */
        const FPropertyInfo* Property = nullptr;

        /** For a member of a settings struct: the member's value in the struct; null otherwise */
        void* Field = nullptr;
    };

    /** A registered settings struct */
    struct FStructEntry
    {
        /** Destructor */
        virtual ~FStructEntry() = default;

        /** The struct's type */
        const FStructInfo* Struct = nullptr;

        /** The struct's values */
        void* Values = nullptr;
    };

    /** A registered settings struct of StructType, which owns its values */
    template <typename StructType>
    struct TStructEntry final : FStructEntry
    {
        /** The values */
        StructType Instance = StructType();
    };

    /** What runs after a change of a settings struct, for one owner */
    struct FStructListener final
    {
        /** Who added it */
        const void* Owner = nullptr;

        /** What runs */
        TFunction<void(const FStructInfo&)> OnChanged;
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

    /** Adds the entry of a new setting and gives it its value; Property and Field are the member it keeps equal to the value, or null */
    FEntry& AddEntry(FSettingDesc Desc, ESettingType Type, FString DefaultText, const FPropertyInfo* Property = nullptr, void* Field = nullptr);

    /** Keeps Entry, a settings struct of type Struct, and adds the setting Prefix.Member, shown under Section, for each
     *  of its members marked Setting */
    void AddStruct(const FStructInfo& Struct, FStringView Prefix, FStringView Section, TUniquePtr<FStructEntry> Entry);

    /** The values of the registered settings struct Struct; a check failure when it is not registered */
    [[nodiscard]] const void* GetStructValues(const FStructInfo& Struct) const;

    /** Runs every listener's OnChanged with Struct */
    void NotifyStructChanged(const FStructInfo& Struct);

    /** Drops the listeners that RemoveOnStructChanged cleared */
    void RemoveClearedListeners();

    /** The member part of the setting name of Property: its name, without the b of a bool */
    [[nodiscard]] static FStringView GetSettingName(const FPropertyInfo& Property);

    /** Writes the value in use of Entry, a member of a settings struct, into the struct */
    static void WriteField(const FEntry& Entry);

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

    /** Every single value under Table, named after the tables above it: [r] VSync = false is r.VSync. Entries that are not a value with a valid name are reported against Path and left out */
    [[nodiscard]] static TArray<FLayerValue> ReadTable(const FTomlNode& Table, FStringView Prefix, FStringView Path);

    /** Text, a value of Type, as a TOML value: bools and whole numbers bare, a float with a point, other text quoted */
    [[nodiscard]] static FString ToTomlValue(ESettingType Type, const FString& Text);

    /** The state of Entry for people */
    [[nodiscard]] FSettingInfo MakeInfo(const FEntry& Entry) const;

    /** The key of Name in the maps: the name in lower case */
    [[nodiscard]] static FString MakeKey(FStringView Name);

    /** True when Name is of the form "area.Name", with letters, digits and '_' between the dots */
    [[nodiscard]] static bool IsValidName(FStringView Name);

    /** The type of value of ValueType */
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

    /** The registered settings structs, in the order they were registered */
    TArray<TUniquePtr<FStructEntry>> Structs;

    /** What runs after a change of a settings struct */
    TArray<FStructListener> StructListeners;

    /** How many NotifyStructChanged calls are running */
    int32 NotifyDepth = 0;
};
