#pragma once

#include "Containers/TArray.h"
#include "Containers/TMap.h"
#include "Containers/TStaticArray.h"
#include "CoreTypes.h"
#include "Misc/Library/FCheck.h"
#include "Misc/MCommandLine.h"
#include "Misc/TResult.h"
#include "Strings/FString.h"
#include "Strings/FStringView.h"
#include "Templates/TFunction.h"
#include "Templates/TOptional.h"
#include "Templates/TUniquePtr.h"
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
concept CSettingValue = std::is_same_v<ValueType, bool> || std::is_same_v<ValueType, int32> || std::is_same_v<ValueType, float> || std::is_same_v<ValueType, FString>;

// What a setting is, given when it is registered
struct FSettingDesc final
{
    /** The area, a dot, then the name, such as "r.VSync". Files, the command line and the console use it, so keep it stable */
    FString Name{};

    /** One line for the console and the settings panels */
    FString Description{};

    /** The section of the settings panels that shows it, such as "Rendering" */
    FString Section{};

    /** For text: the values allowed, compared without regard to case. Empty allows any text */
    TArray<FString> Options{};

    /** True for a setting that is read once, when it is registered. The console cannot change it, and file changes apply at the next start */
    bool bReadOnly = false;

    /** True for a cheat, such as god mode. Shipping builds keep the default value */
    bool bCheat = false;

    /** True for a person's own choice, such as the editor's look. The settings panels save it in the user's file */
    bool bPreference = false;

    /** Runs after the value changes. It must not register or unregister settings */
    TFunction<void()> OnChanged{};
};

// A settings struct, given when it is registered. Each member marked Setting becomes the setting
// Prefix.Member, described by its Tooltip
struct FSettingStructDesc final
{
    /** The area of its settings, such as "audio" for audio.Volume. Keep it stable */
    FString Prefix{};

    /** The section of the settings panels that shows its settings, such as "Audio" */
    FString Section{};

    /** True when its settings are a person's own choices, saved in the user's file */
    bool bPreference = false;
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

    /** What each layer holds for it, indexed by ESettingLayer: the default first, then each layer's text, or nothing where a layer has no value */
    TArray<TOptional<FString>> LayerValues;
};
