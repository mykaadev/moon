#pragma once

#include "CoreMinimal.h"
#include "UI/UITypes.h"

// A section of Project Settings, as the list on the left shows it
struct FSettingsSectionView final
{
    FString Name{};
    FString Group{};
    EUIIcon Icon = EUIIcon::Settings;
    bool bSelected = false;
};

// What the right side of Project Settings shows
enum class ESettingsPage : uint8
{
    Settings,    // Registered settings: a section's, or every match of the search
    General,     // The project file's General fields
    MapsStartup, // The project file's Maps & Startup fields
    Shortcuts,   // The commands with their keys
};

// How a setting's value is edited
enum class ESettingField : uint8
{
    Check,   // On or off
    Choices, // A few named values side by side
    Text,    // Typed text
};

// One layer that holds a value of a setting, as its unfolded row shows it
struct FSettingLayerView final
{
    FString Label{};
    FString Value{};
    FString Note{};
    bool bInUse = false;
};

// One setting's row
struct FSettingRowView final
{
    FString Name{};
    FString DisplayName{};
    FString Tooltip{};
    bool bChanged = false;
    bool bReadOnly = false;
    ESettingField Field = ESettingField::Text;
    bool bOn = false;
    TArray<FString> Choices{};
    int32 Chosen = 0;
    FString Text{};
    FString LayerLabel{};
    EUITone LayerTone = EUITone::Muted;
    bool bCheat = false;
    bool bCanReset = false;
    FString ResetTooltip{};
    bool bUnfolded = false;
    TArray<FSettingLayerView> Layers{};
};

// One command's row in Keyboard Shortcuts
struct FShortcutRowView final
{
    FString Id{};
    FString Title{};
    FString Category{};
    FString KeysLabel{};
    bool bRecording = false;
    bool bConflict = false;
    FString ConflictTooltip{};
    bool bCanReset = false;
    FString ResetTooltip{};
};

// An asset that a project file field can point at, in its menu
struct FAssetChoiceView final
{
    FAssetId Id{};
    FString Label{};
    bool bChosen = false;
};

// The project file's fields, as General and Maps & Startup show them
struct FProjectFileView final
{
    /** Empty when the file reads; otherwise why it does not */
    FString Error{};
    FString SavedIn{};
    FString Name{};
    FString Version{};
    FString Description{};
    FString StartupSceneLabel{};
    TArray<FAssetChoiceView> Scenes{};
    FString GameSettingsLabel{};
    TArray<FAssetChoiceView> DataFiles{};

    /** The registered structs of game settings, for people, that Create can make a file of; empty once the project names a file */
    TArray<FString> CreatableSettings{};
};

// The project file fields that can change
enum class EProjectField : uint8
{
    Version,
    Description,
    StartupScene,
    GameSettings,
};
