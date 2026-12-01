#pragma once

#include "Application/ApplicationClient.h"
#include "AssetId.h"
#include "Commands.h"
#include "CoreMinimal.h"
#include "GameProgram.h"
#include "Settings/Settings.h"
#include "World/World.h"

// The editor of a project. While stopped, it shows and edits its own world, which holds the
// open level. Play copies that world into the application's world and runs the game in it,
// inside the viewport; Stop throws that world away. The panels always work on the shown world.
//
// Every change to the edit world is a command, run through the command registry from the
// menus, the keys, the panels, the command palette and the console, and lands in the undo
// history. Changes to the play world are not kept: Stop throws them away
//
// Owner of:   the edit world, its level and undo history, the commands, the game while it plays, the selection, the toolbar, the panels, the command palette and the level dialogs
// Writes:     Play, TogglePause, Step, Stop, Select, RunCommand, AddEntity, DestroySelection, OpenCommandPalette, OnLevelFilesAdded
// Reads:      GetShownWorld, GetSelection, IsPlaying, IsPaused, GetGame, GetCommands, GetTransactions, GetLevel, GetLevelDialogs, GetProjectName, GetApplication
// Events:     none
// Uses:       the application, whose world is the play world; the game's CreateGame
// Saved:      nothing yet; levels will save the edit world
class MEditor final : public MApplicationClient
{
public: // Functions
    /** An editor for the project ProjectName, which plays the game that InCreateGame makes, and opens InStartupLevel first when it is valid */
    MEditor(FStringView InProjectName, FCreateGameFunction InCreateGame, FAssetId InStartupLevel);

    /** Checks that OnShutdown ran */
    ~MEditor() override;

    MEditor(const MEditor&) = delete;
    MEditor& operator=(const MEditor&) = delete;

    //~ Begin MApplicationClient
    void OnStart(class MApplication& InApplication) override;
    void OnFixedUpdate(class MApplication& InApplication, float FixedDeltaTime) override;
    void OnUpdate(class MApplication& InApplication, float DeltaTime) override;
    void OnRender(class MRenderer& Renderer) override;
    bool OnCloseRequested(class MApplication& InApplication) override;
    void OnShutdown(class MApplication& InApplication) override;
    //~ End MApplicationClient

    /** Starts the game in a new play world */
    void Play();

    /** Pauses the game, or lets it run again */
    void TogglePause();

    /** While paused, runs the game for one fixed step */
    void Step();

    /** Ends the game and throws its world away; the edit world shows again */
    void Stop();

    /** True while the game plays, paused or not */
    [[nodiscard]] bool IsPlaying() const { return Game.IsValid(); }

    /** True while the game is paused */
    [[nodiscard]] bool IsPaused() const { return bPaused; }

    /** The game while it plays, or null */
    [[nodiscard]] class MGame* GetGame() const { return Game.Get(); }

    /** The world the panels show: the play world while playing, the edit world otherwise */
    [[nodiscard]] MWorld& GetShownWorld();

    /** The selected entity, or an invalid handle once it is gone */
    [[nodiscard]] FEntity GetSelection() const { return Selection.IsValid() ? Selection : FEntity(); }

    /** Selects Entity, or nothing when it is invalid */
    void Select(FEntity Entity)
    {
        Selection = Entity;
        SelectedFolder.Clear();
    }

    /** Selects the Outliner folder Folder instead of an entity */
    void SelectFolder(FStringView Folder)
    {
        Selection = FEntity();
        SelectedFolder = FString(Folder);
    }

    /** The selected Outliner folder, or empty */
    [[nodiscard]] const FString& GetSelectedFolder() const { return SelectedFolder; }

    /** True when Entity, or one of its parents, is hidden in the editor's viewport */
    [[nodiscard]] bool IsHiddenInEditor(FEntity Entity) const;

    /** Hides Entity in the editor's viewport, or shows it again. The game still shows it, and nothing is saved */
    void ToggleHiddenInEditor(FEntity Entity);

    /** Runs the command Id for a person, from a menu, a key or a panel. A failure goes to the log and to a notice. The result, or nothing after a failure */
    TOptional<FCommandResult> RunCommand(FStringView Id, const FCommandArguments& Arguments = {});

    /** The commands */
    [[nodiscard]] MCommands& GetCommands() const { return *Commands; }

    /** The edit world's undo history */
    [[nodiscard]] MTransactions& GetTransactions() const { return *Transactions; }

    /** The level open in the edit world */
    [[nodiscard]] class MLevelDocument& GetLevel() const { return *Level; }

    /** The level dialogs: Open Level, Save Level as, and the question before changes are lost */
    [[nodiscard]] class SLevelDialogs& GetLevelDialogs() const { return *LevelDialogs; }

    /** Makes new files in the content folder assets, such as a level just saved, so the Content Browser lists them */
    void OnLevelFilesAdded();

    /** The Content Browser, which the drawer shows */
    [[nodiscard]] class SContentBrowserPanel& GetContentBrowser() const { return *ContentBrowser; }

    /** The drawer along the bottom */
    [[nodiscard]] class SEditorDrawer& GetDrawer() const { return *Drawer; }

    /** Builds the game with the build configuration, then starts it when bRun; the editor's own program is left alone */
    void StartBuild(bool bRun);

    /** Stops the running build */
    void CancelBuild();

    /** The latest build, running or finished, or null */
    [[nodiscard]] const class MProjectBuildTask* GetBuild() const { return Build.Get(); }

    /** The configuration that Build and Build & Run use: Debug, Development or Shipping */
    [[nodiscard]] FString GetBuildConfiguration() const { return BuildConfiguration.Get(); }

    /** Sets the configuration that Build and Build & Run use, for this run and the next */
    void SetBuildConfiguration(FStringView Configuration);

    /** The first lines of the latest build that report errors */
    [[nodiscard]] const TArray<FString>& GetBuildErrors() const { return BuildErrors; }

    /** Adds an entity with a transform to the shown world at Location, and selects it: with entity.create while editing, at once while playing */
    FEntity AddEntity(const FVector& Location);

    /** The world point at the middle of the viewport, where new entities go */
    [[nodiscard]] FVector GetViewCenter() const;

    /** Destroys the selected entity and its children: with entity.delete while editing, at once while playing */
    void DestroySelection();

    /** Opens the command palette */
    void OpenCommandPalette();

    /** The name of the project */
    [[nodiscard]] const FString& GetProjectName() const { return ProjectName; }

    /** The application; valid from OnStart to OnShutdown */
    [[nodiscard]] class MApplication& GetApplication() const;

    /** The project file */
    [[nodiscard]] FString GetProjectFile() const;

    /** What the asset commands use: the registry, the open level, the components and the project file */
    [[nodiscard]] struct FAssetCommandContext GetAssetContext();

    /** The Project Settings window */
    [[nodiscard]] class SProjectSettingsPanel& GetProjectSettings() const { return *ProjectSettings; }

private: // Functions
    /** Registers the editor's commands, and each command in the console */
    void RegisterCommands();

    /** Runs the commands whose shortcuts were pressed. While the game has the keyboard, only the play controls listen */
    void RunShortcuts();

    /** Makes a keys.<command> setting for each command with keys, so people can change them; a changed value becomes the command's keys */
    void RegisterShortcutSettings();

    /** Opens the level that -Level names, or else the project's startup level */
    void OpenFirstLevel();

    /** Writes the open level into the project file as its startup level */
    TResult<FCommandResult> SetStartupLevel();

    /** Follows the running build: its errors go to the log, and its end to a notice */
    void UpdateBuild();

private: // Variables
    /** The name of the project */
    FString ProjectName;

    /** Makes the game when Play starts */
    FCreateGameFunction CreateGame = nullptr;

    /** The level the project starts in */
    FAssetId StartupLevel;

    /** The application, from OnStart to OnShutdown */
    class MApplication* Application = nullptr;

    /** The world the editor edits while stopped */
    TUniquePtr<MWorld> EditWorld;

    /** The edit world's undo history */
    TUniquePtr<MTransactions> Transactions;

    /** The commands */
    TUniquePtr<MCommands> Commands;

    /** The level open in the edit world */
    TUniquePtr<class MLevelDocument> Level;

    /** The ids of the console commands that run registered commands */
    TArray<FString> ConsoleCommands;

    /** The game while it plays */
    TUniquePtr<class MGame> Game;

    /** True while the game is paused */
    bool bPaused = false;

    /** The selected entity */
    FEntity Selection;

    /** The selected Outliner folder */
    FString SelectedFolder;

    /** The numbers of the entities hidden in the editor's viewport */
    TArray<uint32> HiddenInEditor;

    /** The menu bar with the play controls */
    TUniquePtr<class SEditorToolbar> Toolbar;

    /** The Viewport panel */
    TUniquePtr<class SViewportPanel> Viewport;

    /** The Outliner panel */
    TUniquePtr<class SOutlinerPanel> Outliner;

    /** The Details panel */
    TUniquePtr<class SDetailsPanel> Details;

    /** The Content Browser panel */
    TUniquePtr<class SContentBrowserPanel> ContentBrowser;

    /** The History panel */
    TUniquePtr<class SHistoryPanel> History;

    /** The command palette */
    TUniquePtr<class SCommandPalette> Palette;

    /** The level dialogs */
    TUniquePtr<class SLevelDialogs> LevelDialogs;

    /** The status bar */
    TUniquePtr<class SEditorStatusBar> StatusBar;

    /** The drawer */
    TUniquePtr<class SEditorDrawer> Drawer;

    /** The Agent Session panel */
    TUniquePtr<class SAgentPanel> AgentPanel;

    /** The Project Settings window */
    TUniquePtr<class SProjectSettingsPanel> ProjectSettings;

    /** The names of the keys settings */
    TArray<FString> ShortcutSettings;

    /** The latest build */
    TUniquePtr<class MProjectBuildTask> Build;

    /** The configuration of Build and Build & Run */
    TSetting<FString> BuildConfiguration;

    /** The first lines of the latest build that report errors */
    TArray<FString> BuildErrors;

    /** The part of the latest build's output that is not a whole line yet */
    FString BuildLinePart;
};
