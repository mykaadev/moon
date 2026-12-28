#pragma once

#include "Core/Containers/Types/TArray.h"
#include "Core/Containers/Types/TMap.h"
#include "Core/Containers/Types/TStaticArray.h"
#include "Core/Misc/Libraries/LCheckLibrary.h"
#include "Core/Misc/Types/FCommandLine.h"
#include "Core/Misc/Types/TResult.h"
#include "Core/Modules/Registries/MRegistry.h"
#include "Core/Reflection/Libraries/LReflectionLibrary.h"
#include "Core/Settings/Types/SettingsTypes.h"
#include "Core/Settings/Types/TSetting.h"
#include "Core/Strings/Types/FString.h"
#include "Core/Types/CoreTypes.h"

class FTomlNode;
#include "Core/Strings/Types/FStringView.h"
#include "Core/Templates/Types/TFunction.h"
#include "Core/Templates/Types/TOptional.h"
#include "Core/Templates/Types/TUniquePtr.h"

#include <type_traits>

// Typed settings in layers, each overriding the ones before
class MSettingRegistry final : public MRegistry
{
public: // Functions
    /** Empty settings, which take new settings at any time */
    MSettingRegistry() { bRegistersAfterFreeze = true; }

    /** Destructor */
    ~MSettingRegistry() override;

    MSettingRegistry(const MSettingRegistry&) = delete;
    MSettingRegistry& operator=(const MSettingRegistry&) = delete;

    /** Adds a setting with its default and returns a handle; the name must be new, "area.Name" */
    template <IsSettingValue ValueType>
    [[nodiscard]] TSetting<ValueType> Register(FSettingDesc Desc, ValueType Default)
    {
        FEntry& Entry = AddEntry(MoveTemp(Desc), GetTypeOf<ValueType>(), ToText(Default));
        return TSetting<ValueType>(&GetStorage<ValueType>(Entry));
    }

    /** Adds a setting for each Setting-marked member of StructType; returns its live values */
    template <typename StructType>
        requires(!IsSettingValue<StructType>)
    const StructType& Register()
    {
        TUniquePtr<TStructEntry<StructType>> Entry = MakeUnique<TStructEntry<StructType>>();
        Entry->Values = &Entry->Instance;
        const StructType& Values = Entry->Instance;
        AddStruct(LReflectionLibrary::GetStruct<StructType>(), StructType::Prefix, StructType::Section, MoveTemp(Entry));
        return Values;
    }

    /** The values of the registered settings struct StructType */
    template <typename StructType>
        requires(!IsSettingValue<StructType>)
    [[nodiscard]] const StructType& GetSettings() const
    {
        return *static_cast<const StructType*>(GetStructValues(LReflectionLibrary::GetStruct<StructType>()));
    }

    /** Runs OnChanged after each change to a registered settings struct, until removed by Owner */
    void AddOnStructChanged(const void* Owner, TFunction<void(const FStructInfo&)> OnChanged);

    /** Stops running what AddOnStructChanged gave for Owner */
    void RemoveOnStructChanged(const void* Owner);

    /** A handle to the registered setting Name, or an empty handle when there is none of ValueType */
    template <IsSettingValue ValueType>
    [[nodiscard]] TSetting<ValueType> Find(FStringView Name) const
    {
        const FEntry* const Entry = FindEntry(Name);
        return Entry != nullptr && Entry->Type == GetTypeOf<ValueType>() ? TSetting<ValueType>(&GetStorage<ValueType>(*Entry))
                                                                         : TSetting<ValueType>();
    }

    /** Removes the setting Name. Its handles become invalid; its values in the layers are kept */
    void Unregister(FStringView Name);

    /** Replaces the values of Layer with the TOML file at Path; a missing file leaves it empty */
    TResult<void> LoadFile(ESettingLayer Layer, FStringView Path);

    /** Writes the values of Layer to its file, or removes it when none is left; fails without a file, or after a LoadFile that failed */
    TResult<void> SaveFile(ESettingLayer Layer) const;

    /** Puts the -area.Name=Value arguments of CommandLine into the command-line layer */
    void LoadCommandLine(const FCommandLine& CommandLine);

    /** Why Text cannot be a value of the setting Name */
    [[nodiscard]] TResult<void> CheckValue(FStringView Name, FStringView Text) const;

    /** Sets Name to the value in Text, in Layer; fails for bad names, read-only or bad text */
    TResult<void> SetValue(FStringView Name, FStringView Text, ESettingLayer Layer);

    /** Removes the value of Name from Layer, so the layers below decide again */
    void ResetValue(FStringView Name, ESettingLayer Layer);

    /** Does SetValue, then saves Layer's file with what others changed in it; a run without that file keeps the value until it ends */
    [[nodiscard]] TResult<void> SetAndSave(FStringView Name, FStringView Text, ESettingLayer Layer);

    /** Does ResetValue, then saves Layer's file with what others changed in it, when the run has one */
    [[nodiscard]] TResult<void> ResetAndSave(FStringView Name, ESettingLayer Layer);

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

        /** How many were registered before it */
        int32 Order = 0;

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

    /** Reads the file of Layer again when its text is not the one last read or written, so that a save keeps what others changed */
    void ReadChangedFile(ESettingLayer Layer);

    /** Adds the entry of a new setting and gives it its value */
    FEntry& AddEntry(FSettingDesc Desc, ESettingType Type, FString DefaultText, const FPropertyInfo* Property = nullptr, void* Field = nullptr);

    /** Keeps a settings struct and adds a setting for each Setting-marked member */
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

    /** Gives Entry the value of its highest valid layer and calls OnChanged when it changed */
    void Resolve(FEntry& Entry);

    /** Resolves every entry, for example after a layer changed */
    void ResolveAll();

    /** The value in Text as canonical text of Type; empty when Text is not such a value */
    [[nodiscard]] static TOptional<FString> Normalize(const FEntry& Entry, FStringView Text);

    /** True when Value is within the Min and Max of Entry */
    [[nodiscard]] static bool IsInRange(const FEntry& Entry, double Value);

    /** The numbers that Entry takes, such as " from 0 to 1"; empty when it takes all */
    [[nodiscard]] static FString GetRangeText(const FEntry& Entry);

    /** Every single value under Table, named after the tables above it, such as r.VSync */
    [[nodiscard]] static TArray<FLayerValue> ReadTable(const FTomlNode& Table, FStringView Prefix, FStringView Path);

    /** Text, a value of Type, as a TOML value */
    [[nodiscard]] static FString ToTomlValue(ESettingType Type, const FString& Text);

    /** The state of Entry for people */
    [[nodiscard]] FSettingInfo MakeInfo(const FEntry& Entry) const;

    /** The key of Name in the maps: the name in lower case */
    [[nodiscard]] static FString MakeKey(FStringView Name);

    /** True when Name is of the form "area.Name", with letters, digits and '_' between the dots */
    [[nodiscard]] static bool IsValidName(FStringView Name);

    /** The type of value of ValueType */
    template <IsSettingValue ValueType>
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
    template <IsSettingValue ValueType>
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

    /** How many settings were registered so far */
    int32 Registered = 0;

    /** The values of each layer, by key. Values of settings not registered yet are kept */
    TStaticArray<TMap<FString, FLayerValue>, LayerCount> Layers;

    /** The file of each layer, or empty */
    TStaticArray<FString, LayerCount> Files;

    /** The text of each layer's file as it was last read or written; unset before the first read */
    mutable TStaticArray<TOptional<FString>, LayerCount> FileTexts;

    /** Why the file of each layer could not be read, or empty */
    TStaticArray<FString, LayerCount> LoadErrors;

    /** The registered settings structs, in the order they were registered */
    TArray<TUniquePtr<FStructEntry>> Structs;

    /** What runs after a change of a settings struct */
    TArray<FStructListener> StructListeners;

    /** How many NotifyStructChanged calls are running */
    int32 NotifyDepth = 0;
};
