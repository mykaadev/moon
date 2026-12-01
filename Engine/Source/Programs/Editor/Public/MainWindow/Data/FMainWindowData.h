#pragma once

#include "CoreMinimal.h"
#include "UI/UITypes.h"
#include "UI/Data/FUIStyle.h"

// The main window's menus of its own, by name
enum class EMainMenu : uint8
{
    File,
    Edit,
    Entity,
    Build,
    Tools,
    Help,
};

// What the main window's menu items do that is not a command
enum class EMainWindowAction : uint8
{
    NewScene,
    OpenScene,     // Value: the scene
    ShowOpenScene,
    SaveAll,
    SaveSceneAs,
    FocusPanel,    // Value: the panel's id
    ToggleContent,
    SetConfiguration, // Value: Debug, Development or Shipping
    OpenDocument,  // Value: the path in the engine's folder
    OpenPalette,
    ShowAbout,
};

// The play controls in the middle of the bar
struct FPlayControlsView final
{
    FString PlayLabel{};
    EUIIcon PlayIcon = EUIIcon::Play;
    EUITone PlayTone = EUITone::Ok;
    FString PlayTooltip{};
    bool bCanStep = false;
    bool bCanStop = false;
    bool bPlaying = false;
};

// The end of the bar: Save, the configuration, Build & Run, the agent's chip
struct FToolbarView final
{
    FString SaveLabel{};
    bool bCanSave = false;
    FString SaveTooltip{};
    FString Configuration{};
    FString BuildLabel{};
    bool bBuilding = false;
    FString BuildTooltip{};
    FString AgentChip{};
    bool bAgentConnected = false;
    FString AgentTooltip{};
};

// The status bar along the bottom
struct FStatusBarView final
{
    /** What the editor does now, and the tone of its chip */
    FString State{};
    EUITone StateTone = EUITone::Accent;

    /** The scene and its entities */
    FString Scene{};

    /** The configuration and compiler that built this editor, and the repository's branch */
    FString BuildText{};
    FString Branch{};
};

// The dialog of a failed Build & Run
struct FBuildFailedView final
{
    FString Summary{};
    TArray<FString> Errors{};
};

// The About dialog
struct FAboutView final
{
    FString Version{};
    FString Project{};
    FString EngineFolder{};
};

// The main window's state: the one source of truth for the menu bar and the status bar, which
// only their library reads and writes. The editor keeps it
struct FMainWindowData final
{
    /** A dialog to open in the next frame: the failed build's, or About */
    bool bOpenBuildFailed = false;
    bool bOpenAbout = false;

    /** The branch of the project's repository, found once */
    FString Branch{};
    bool bBranchFound = false;
};
