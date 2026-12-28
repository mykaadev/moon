#pragma once

#include "Core/CoreMinimal.h"
#include "EditorFramework/Properties/Types/PropertiesTypes.h"
#include "UI/Types/UITypes.h"

// A section of Project Settings, as the list on the left shows it
struct FSettingsSectionView final
{
    /** A section without a name yet */
    FSettingsSectionView() = default;

    /** The section InName, listed under InGroup with InIcon */
    FSettingsSectionView(FString InName, FString InGroup, FUIIcon InIcon)
        : Name(MoveTemp(InName))
        , Group(MoveTemp(InGroup))
        , Icon(InIcon)
    {
    }

    /** Its name, such as "Rendering" */
    FString Name;

    /** The group it is listed under: "Project" or "Editor" */
    FString Group;

    /** Its icon */
    FUIIcon Icon = EUIIcon::Settings;

    /** True for a section of preferences, which go to the user's own file */
    bool bPreference = false;

    /** True when it is the section shown */
    bool bSelected = false;
};

// What the right side of Project Settings shows
enum class ESettingsPage : uint8
{
    Settings,    // Registered settings: a section's, or every match of the search
    General,     // The project file's General fields
    MapsStartup, // The project file's Scenes & Startup fields
    Shortcuts,   // The commands with their keys
};

// How a setting's value is edited
enum class ESettingField : uint8
{
    Check,   // On or off
    Choices, // A few named values side by side
    List,    // Many named values, in a menu
    Integer, // A whole number, dragged or typed
    Number,  // A number, dragged or typed, with a slider when it has both limits
    Text,    // Typed text
};

// One layer that holds a value of a setting, as its unfolded row shows it
struct FSettingLayerView final
{
    /** The layer's name, indented */
    FString Label;

    /** The value it holds */
    FString Value;

    /** "in use", or "overridden" with the layer's file */
    FString Note;

    /** True when its value is the one in use */
    bool bInUse = false;
};

// One setting's row
struct FSettingRowView final
{
    /** The setting's name, such as "p.FixedStepRate" */
    FString Name;

    /** Its name for people, such as "Fixed Step Rate" */
    FString DisplayName;

    /** The section over it while a search shows several; empty for the ones under the first */
    FString Heading;

    /** Its name, description and default */
    FString Tooltip;

    /** True when a layer above the defaults sets it */
    bool bChanged = false;

    /** True when it is read once at start, so changes apply at the next start */
    bool bReadOnly = false;

    /** How its value is edited */
    ESettingField Field = ESettingField::Text;

    /** For a check: true when on */
    bool bOn = false;

    /** For choices and a list: the named values */
    TArray<FString> Choices;

    /** For choices and a list: what each is called for people */
    TArray<FString> ChoiceLabels;

    /** For a number: the value, its limits and what it counts */
    float Number = 0.0f;
    TOptional<float> Min;
    TOptional<float> Max;
    FString Units;

    /** For choices and a list: the index of the value in use */
    int32 Chosen = 0;

    /** For text: the text in the field */
    FString Text;

    /** The name of the layer its value comes from; empty where it comes from the default or the layer that this window writes */
    FString LayerLabel;

    /** The tone of that layer's chip */
    EUITone LayerTone = EUITone::Muted;

    /** True for a cheat, which shipping builds keep at its default */
    bool bCheat = false;

    /** True when the target layer holds a value that a reset takes out */
    bool bCanReset = false;

    /** The reset arrow's tooltip */
    FString ResetTooltip;

    /** True when more than the default has a value, so there are layers to show */
    bool bHasLayers = false;

    /** True when it shows each layer's value under it */
    bool bUnfolded = false;

    /** When unfolded: each layer that holds a value */
    TArray<FSettingLayerView> Layers;
};

// One command's row in Keyboard Shortcuts
struct FShortcutRowView final
{
    /** The command's id */
    FString Id;

    /** The command's title */
    FString Title;

    /** The command's category */
    FString Category;

    /** Its keys, a dash for none, or a prompt while recording */
    FString KeysLabel;

    /** True while the next keys pressed become its keys */
    bool bRecording = false;

    /** True when another command has the same keys */
    bool bConflict = false;

    /** The commands that share its keys */
    FString ConflictTooltip;

    /** True when its keys differ from its default */
    bool bCanReset = false;

    /** The reset arrow's tooltip, with the default keys */
    FString ResetTooltip;
};

// An asset that a project file field can point at, in its menu
struct FAssetChoiceView final
{
    /** The asset; none for the None entry */
    FAssetId Id;

    /** Its name */
    FString Label;

    /** Its path, such as "Content/Scenes/Arena"; empty for the None entry */
    FString Path;

    /** True when the field points at it */
    bool bChosen = false;

    /** True when the choice cannot change */
    bool bLocked = false;
};

// The project file's fields, as General and Scenes & Startup show them
struct FProjectFileView final
{
    /** Empty when the file reads; otherwise why it does not */
    FString Error;

    /** The project's name */
    FString Name;

    /** The name that players see, as typed */
    FString Title;

    /** The closed field of the icon, a texture */
    FPropertyPickerView Icon;

    /** The version, as typed */
    FString Version;

    /** The description, as typed */
    FString Description;

    /** True when a shared game is packed, and when the base game is encrypted */
    bool bPacked = true;
    bool bEncrypted = false;

    /** The closed field of the startup scene */
    FPropertyPickerView StartupScene;

    /** Every scene, chosen when a shared game has it */
    TArray<FAssetChoiceView> SharedScenes;

    /** True when a shared game has every scene, new ones too */
    bool bEveryScene = false;

    /** The closed field of the .input file of the player's actions */
    FPropertyPickerView InputActions;

    /** The closed field of the game settings data file */
    FPropertyPickerView GameSettings;

    /** The registered game settings structs Create can make a file of */
    TArray<FString> CreatableSettings;
};

// The project file fields that can change
enum class EProjectField : uint8
{
    Title,        // The name that players see
    Icon,         // The picture that is the icon of the game
    Version,      // The project's version
    Description,  // The project's description
    StartupScene, // The scene the game opens first
    InputActions, // The .input file with the player's actions
    GameSettings, // The data file of the game's settings
};
