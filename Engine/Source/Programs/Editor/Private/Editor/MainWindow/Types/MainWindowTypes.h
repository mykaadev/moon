#pragma once

#include "Core/CoreMinimal.h"
#include "UI/Types/UITypes.h"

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
    FUIIcon PlayIcon = EUIIcon::Play;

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

// One tab of the documents' row: an open scene or prefab, or another panel in the documents' area
struct FDocumentRowTab final
{
    /** The name on the tab */
    FString Name;

    /** The icon before the name */
    FUIIcon Icon = EUIIcon::Map;

    /** The icon's color */
    FColor IconColor;

    /** True for the tab in front */
    bool bActive = false;

    /** True when it has changes that are not saved */
    bool bUnsaved = false;

    /** True when it can close */
    bool bCanClose = false;

    /** The tab's tooltip */
    FString Tooltip;

    /** The scene or prefab document it shows, or IndexNone for a panel */
    int32 Document = IndexNone;

    /** The panel it shows, for a tab that is not a document */
    FName Panel;
};

// The row under the main bar: a tab for each document of the main window, and + to open another scene
struct FDocumentRowView final
{
    /** The tabs: the scene, its prefabs, then the other documents */
    TArray<FDocumentRowTab> Tabs;

    /** True when + can open another scene */
    bool bCanOpenOther = false;
};

// What the documents' row last came to rest on
struct FDocumentRowRest final
{
    [[nodiscard]] bool operator==(const FDocumentRowRest& Other) const = default;

    /** The tab in front */
    int32 Active = IndexNone;

    /** The room the tabs had, in pixels */
    float Room = 0.0f;
};
