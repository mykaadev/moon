#pragma once

#include "CoreMinimal.h"
#include "UI/UITypes.h"

// The main window's menus of its own, by name
enum class EMainMenu : uint8
{
    File,
    Edit,
    Entity,
    Window,
    Build,
    Help,
};

// What the main window's menu items do that is not a command
enum class EMainWindowAction : uint8
{
    NewScene,         // A new scene
    ShowOpenScene,    // The open-scene dialog
    SaveAll,          // Saves every open document
    ShowSaveAs,       // The Save Scene As dialog
    FocusPanel,       // Shows the panel whose id is Value
    TogglePanel,      // Closes the panel whose id is Value when it is in front, otherwise shows it
    AddComponent,     // Opens the Details' menu of components to add
    SetConfiguration, // Sets the build configuration in Value: Debug, Development or Shipping
    OpenDocument,     // Opens the file at Value in the engine's folder
    ShowAbout,        // The About dialog
};

// The play controls in the middle of the bar
struct FPlayControlsView final
{
    /** Play, Pause or Resume */
    FString PlayLabel;

    /** The play button's icon */
    EUIIcon PlayIcon = EUIIcon::Play;

    /** The play button's color */
    EUITone PlayTone = EUITone::Ok;

    /** What the play button does */
    FString PlayTooltip;

    /** Whether one fixed step can run */
    bool bCanStep = false;

    /** Whether Stop is available */
    bool bCanStop = false;

    /** Whether the view is free while the game plays */
    bool bEjected = false;

    /** Whether the game plays */
    bool bPlaying = false;
};

// The end of the bar: Save, the configuration, Build & Run Game
struct FToolbarView final
{
    /** Save, with the count of unsaved changes */
    FString SaveLabel;

    /** Whether anything is unsaved */
    bool bCanSave = false;

    /** What Save would save */
    FString SaveTooltip;

    /** The build configuration with its menu arrow */
    FString Configuration;

    /** Build & Run Game, or Cancel Build */
    FString BuildLabel;

    /** Whether a build runs */
    bool bBuilding = false;

    /** What the build button does */
    FString BuildTooltip;
};

// The status bar along the bottom
struct FStatusBarView final
{
    /** What the editor does now */
    FString State;

    /** The color of the state's chip */
    EUITone StateTone = EUITone::Accent;

    /** The scene and its entities */
    FString Scene;

    /** The configuration and compiler that built this editor */
    FString BuildText;

    /** The repository's branch */
    FString Branch;
};

// The dialog of a failed build
struct FBuildFailedView final
{
    /** What did not work */
    FString Title;

    /** One line on what failed */
    FString Summary;

    /** The first errors */
    TArray<FString> Errors;
};

// The About dialog
struct FAboutView final
{
    /** The version and the build */
    FString Version;

    /** The open project's name */
    FString Project;

    /** The engine's folder */
    FString EngineFolder;
};
