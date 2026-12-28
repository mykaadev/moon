#pragma once

#include "Core/Containers/Types/TArray.h"
#include "Core/Containers/Types/TMap.h"
#include "Core/Containers/Types/TStaticArray.h"
#include "Core/Misc/Libraries/LCheckLibrary.h"
#include "Core/Misc/Types/FCommandLine.h"
#include "Core/Misc/Types/TResult.h"
#include "Core/Strings/Types/FString.h"
#include "Core/Strings/Types/FStringView.h"
#include "Core/Templates/Types/TFunction.h"
#include "Core/Templates/Types/TOptional.h"
#include "Core/Templates/Types/TUniquePtr.h"
#include "Core/Types/CoreTypes.h"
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

    /** The user's own settings file; in a released game, the player's */
    User,

    /** -area.Name=Value arguments */
    CommandLine,

    /** Values typed into the console. They last until the program quits */
    Console,
};

// The type of value a setting holds
enum class ESettingType : uint8
{
    Bool,
    Int,
    Float,
    Text,
};

// The types a setting can hold
template <typename ValueType>
concept IsSettingValue = std::is_same_v<ValueType, bool> || std::is_same_v<ValueType, int32> || std::is_same_v<ValueType, float> || std::is_same_v<ValueType, FString>;

// What a setting is, given when it is registered
struct FSettingDesc final
{
    /** The area, a dot, then the name, such as "r.VSync"; keep it stable */
    FString Name;

    /** One line for the console and the settings panels */
    FString Description;

    /** The section of the settings panels that shows it, such as "Rendering" */
    FString Section;

    /** For text: the values allowed, compared without regard to case. Empty allows any text */
    TArray<FString> Options;

    /** For a number: the smallest and largest value allowed; unset for no limit */
    TOptional<float> Min;
    TOptional<float> Max;

    /** For a number: what it counts, such as "cm", which the settings panels show behind it */
    FString Units;

    /** True for one that is rarely changed by hand, such as the width of a panel. The settings panels fold it away */
    bool bAdvanced = false;

    /** True for a setting read once at registration; the console cannot change it */
    bool bReadOnly = false;

    /** True for a cheat, such as god mode. Shipping builds keep the default value */
    bool bCheat = false;

    /** True for a person's own choice, such as the editor's look */
    bool bPreference = false;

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

    /** The section of the settings panels that shows it, or empty */
    FString Section;

    /** The type of value */
    ESettingType Type = ESettingType::Bool;

    /** For text: the values allowed */
    TArray<FString> Options;

    /** For a number: the smallest and largest value allowed; unset for no limit */
    TOptional<float> Min;
    TOptional<float> Max;

    /** For a number: what it counts, or empty */
    FString Units;

    /** Its place among all settings by when they were registered, so the members of a struct keep their order */
    int32 Order = 0;

    /** True for one that is rarely changed by hand */
    bool bAdvanced = false;

    /** True when the console cannot change it */
    bool bReadOnly = false;

    /** True for a cheat */
    bool bCheat = false;

    /** True for a person's own choice, saved in the user's file */
    bool bPreference = false;

    /** The value in use, as text */
    FString Value;

    /** The registered default, as text */
    FString DefaultValue;

    /** The layer that the value comes from */
    ESettingLayer Source = ESettingLayer::Default;

    /** What each layer holds for it, indexed by ESettingLayer; empty where a layer has none */
    TArray<TOptional<FString>> LayerValues;
};
