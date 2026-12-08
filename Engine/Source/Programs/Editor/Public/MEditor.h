#pragma once

#include "Application/MApplicationClient.h"
#include "Assets/FAssetId.h"
#include "Commands/MCommands.h"
#include "Common/Data/FAssetThumbnailData.h"
#include "CoreMinimal.h"
#include "GameProgram.h"
#include "MainWindow/Data/FMainWindowData.h"
#include "SceneDialogs/Data/FSceneDialogsData.h"
#include "SceneEditing/Library/FSceneProblems.h"
#include "Settings/MSettings.h"
#include "World/MWorld.h"

// The editor of a project: it edits the open documents through undoable commands, and Play
// runs the game in a play world of its own, shown in the viewport, which Stop throws away
class MEditor final : public MApplicationClient
{
public: // Functions
    /**
     * An editor for the project ProjectName, which plays the game that InCreateGame makes, and opens InStartupScene
     * first when it is valid
     */
    MEditor(FStringView InProjectName, FCreateGameFunction InCreateGame, FAssetId InStartupScene);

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

    /** True while the open documents' worlds still make something the viewport will show, such as terrain chunks; false during Play, when they stand still */
    [[nodiscard]] bool IsLoading() const override;
    //~ End MApplicationClient

    /**
     * Starts the game in a new play world; with bSimulate, the world runs without the game's controls and the view
     * stays free. Start asks the game to start its player there, as Play from Here does
     */
    void Play(bool bSimulate = false, TOptional<FVector> Start = {});

    /** Runs the active prefab's copy in the play world, with its physics, flipbooks and behaviors, but no game; Stop ends it */
    void SimulatePrefab();

    /** True while a prefab's copy runs in the play world */
    [[nodiscard]] bool IsSimulatingPrefab() const { return bSimulatingPrefab; }

    /**
     * True while the game plays and the view has left the game's camera: the editor's view moves freely, and the game's
     * controls are muted
     */
    [[nodiscard]] bool IsEjected() const { return Game.IsValid() && bEjected; }

    /** True while the viewport shows the game through its own camera, with its controls */
    [[nodiscard]] bool IsViewingGame() const { return Game.IsValid() && !bEjected; }

    /** Leaves the game's camera and mutes its controls, or takes them back */
    void SetEjected(bool bInEjected);

    /** Game time for each second of real time, the setting p.TimeScale */
    [[nodiscard]] float GetTimeScale() const;

    /** Sets the game's time scale for this run of the editor */
    void SetTimeScale(float Scale);

    /** Pauses the game, or lets it run again */
    void TogglePause();

    /** While paused, runs the game for one fixed step */
    void Step();

    /** Ends the game or the prefab's simulation and throws the play world away; the edit world shows again */
    void Stop();

    /** True while the play world shows, for the game or a prefab's simulation, paused or not */
    [[nodiscard]] bool IsPlaying() const { return Game.IsValid() || bSimulatingPrefab; }

    /** True while the game is paused */
    [[nodiscard]] bool IsPaused() const { return bPaused; }

    /** The game while it plays, or null */
    [[nodiscard]] class MGame* GetGame() const { return Game.Get(); }

    /** The world the panels show: the play world while it runs, the edit world otherwise */
    [[nodiscard]] MWorld& GetShownWorld();

    /** The primary selected entity, the one picked last, or an invalid handle when nothing is selected */
    [[nodiscard]] MEntity GetSelection() const;

    /** Every selected entity that still exists, the primary one last */
    [[nodiscard]] TArray<MEntity> GetSelectedEntities() const;

    /** True when Entity is one of the selected entities */
    [[nodiscard]] bool IsSelected(MEntity Entity) const { return Entity.IsValid() && Selected.Contains(Entity); }

    /** Selects Entity alone, or nothing when it is invalid; a generated entity selects the nearest parent that is not generated */
    void Select(MEntity Entity);

    /** Adds Entity to the selection as the primary one, or takes it out when it is selected; for Ctrl and a click */
    void ToggleSelected(MEntity Entity);

    /** Selects Entities, the last one primary; for Shift and a click over a range */
    void SelectMany(TArrayView<const MEntity> Entities);

    /** Selects the Outliner folder Folder instead of an entity */
    void SelectFolder(FStringView Folder)
    {
        Selected.SetNum(0);
        SelectedFolder = FString(Folder);
    }

    /** The selected Outliner folder, or empty */
    [[nodiscard]] const FString& GetSelectedFolder() const { return SelectedFolder; }

    /** True when Entity, or one of its parents, is hidden in the editor's viewport */
    [[nodiscard]] bool IsHiddenInEditor(MEntity Entity) const;

    /** Hides Entity in the editor's viewport, or shows it again. The game still shows it, and nothing is saved */
    void ToggleHiddenInEditor(MEntity Entity);

    /** How many times what the editor hides changed, so views that keep what they draw know to look again */
    [[nodiscard]] uint32 GetHiddenChanges() const { return HiddenChanges; }

    /**
     * Runs the command Id for a person, from a menu, a key or a panel. A failure goes to the log and to a notice. The
     * result, or nothing after a failure
     */
    TOptional<FCommandResult> RunCommand(FStringView Id, const MCommandArguments& Arguments = {});

    /** The commands */
    [[nodiscard]] MCommands& GetCommands() const { return *Commands; }

    /** The edit world's undo history */
    [[nodiscard]] MTransactions& GetTransactions() const;

    /** The file of the document that the panels show: the scene, or an open prefab */
    [[nodiscard]] class MSceneDocument& GetActiveFile() const;

    /** The scene, the first document, which Play runs and the scene dialogs open and save, whichever document is active */
    [[nodiscard]] class MSceneDocument& GetSceneDocument() const;

    /** The open documents, the scene first */
    [[nodiscard]] TArray<class MEditorDocument*> GetDocuments() const;

    /** The index of the document that the panels show */
    [[nodiscard]] int32 GetActiveDocument() const { return ActiveDocument; }

    /** Shows the document Index in the panels: the commands work on it, and the selection starts empty */
    void ActivateDocument(int32 Index);

    /**
     * Opens the prefab Reference, such as Prefabs/Ship, in a tab of its own, or shows its tab when it is open. Returns
     * how many entities it has
     */
    TResult<int32> OpenPrefabDocument(FStringView Reference);

    /** Closes the prefab tab Index, losing what it did not save; the scene's tab does not close */
    void CloseDocument(int32 Index);

    /** A number that changes whenever the panels show another document or the document reopens, so views can follow */
    [[nodiscard]] uint64 GetDocumentSerial() const;

    /** Reopens each prefab tab that has no unsaved changes, after its files changed beside it, such as by prefab.apply */
    void ReopenSavedPrefabs();

    /** Runs the command Id on the scene, whichever document is active, such as for a prefab's instances */
    TOptional<FCommandResult> RunCommandInScene(FStringView Id, const MCommandArguments& Arguments = {});

    /** The scene dialogs: Open Scene, Save Scene as, and the question before changes are lost */
    [[nodiscard]] FSceneDialogsData& GetSceneDialogsData() { return SceneDialogsData; }

    /** The menu bar's and the status bar's state */
    [[nodiscard]] FMainWindowData& GetMainWindowData() { return MainWindowData; }

    /** What was loaded to picture assets */
    [[nodiscard]] FAssetThumbnailData& GetThumbnails() { return Thumbnails; }

    /** Makes new files in the content folder assets, such as a scene just saved, so the Content Browser lists them */
    void OnSceneFilesAdded();

    /** The Content Browser panel */
    [[nodiscard]] class SContentBrowserPanel& GetContentBrowser() const { return *ContentBrowser; }

    /** The problems of the edit world, found again after each change and once a second */
    [[nodiscard]] const TArray<FSceneProblem>& GetProblems();

    /** Builds the game with the build configuration, then starts it when bRun; the editor's own program is left alone */
    void StartBuild(bool bRun);

    /** Stops the running build */
    void CancelBuild();

    /** The latest build, running or finished, or null */
    [[nodiscard]] const class MProjectBuildTask* GetBuild() const { return Build.Get(); }

    /** True while a build runs */
    [[nodiscard]] bool IsBuilding() const;

    /** The configuration that Build and Build & Run use: Debug, Development or Shipping */
    [[nodiscard]] FString GetBuildConfiguration() const { return BuildConfiguration.Get(); }

    /** Sets the configuration that Build and Build & Run use, for this run and the next */
    void SetBuildConfiguration(FStringView Configuration);

    /** The first lines of the latest build that report errors */
    [[nodiscard]] const TArray<FString>& GetBuildErrors() const { return BuildErrors; }

    /**
     * Adds an entity with a transform to the shown world at Location, and selects it: with entity.create while editing,
     * at once while playing
     */
    MEntity AddEntity(const FVector& Location);

    /** The world point at the middle of the viewport, where new entities go */
    [[nodiscard]] FVector GetViewCenter() const;

    /** Destroys the selected entity and its children: with entity.delete while editing, at once while playing */
    void DestroySelection();

    /** Opens the command palette */
    void OpenCommandPalette();

    /**
     * Holds back the keys of the commands for this frame and the next, such as while the viewport flies with W, A, S
     * and D; call it each frame the keys belong to something else
     */
    void HoldShortcuts();

    /**
     * Holds back the command whose keys are Shortcut for this frame and the next, such as F while the mouse is over a
     * panel that reads F itself; call it each frame
     */
    void HoldShortcut(FStringView Shortcut);

    /** The name of the project */
    [[nodiscard]] const FString& GetProjectName() const { return ProjectName; }

    /** The application; valid from OnStart to OnShutdown */
    [[nodiscard]] class MApplication& GetApplication() const;

    /** The session's debug drawing, which also holds the view modes; null without one */
    [[nodiscard]] class MDebugDraw* GetDebugDraw() const;

    /** The project file */
    [[nodiscard]] FString GetProjectFile() const;

    /** What the asset commands use: the registry, the open scene, the components and the project file */
    [[nodiscard]] struct FAssetCommandContext GetAssetContext();

    /** The Project Settings window */
    [[nodiscard]] class SProjectSettingsPanel& GetProjectSettings() const { return *ProjectSettings; }

private: // Functions
    /** Entity, or for a generated entity the nearest parent that is not generated; invalid when there is none */
    [[nodiscard]] static MEntity GetSelectable(MEntity Entity);

    /** Fills the play world, made fresh, with copies of the objects of World */
    void CopyIntoPlayWorld(MWorld& World);

    /** Makes the editor.BuildConfiguration setting, offering every build configuration */
    void RegisterBuildConfiguration();

    /** Makes and starts the panels, bars and dialogs */
    void CreatePanels();

    /** Stops and destroys the panels, bars and dialogs */
    void DestroyPanels();

    /** Follows -RestoreSession and -Play */
    void ReadCommandLine();

    /** A new empty document */
    [[nodiscard]] TUniquePtr<class MEditorDocument> MakeDocument() const;

    /** True when any open document has unsaved changes */
    [[nodiscard]] bool HasUnsavedChanges() const;

    /** Registers the editor's commands, and each command in the console */
    void RegisterCommands();

    /** Registers the scene, world, asset and prefab commands of the authoring libraries */
    void RegisterLibraryCommands();

    /** Registers undo, redo and the command palette */
    void RegisterEditCommands();

    /** Registers Play, Eject and the time scale */
    void RegisterPlayCommands();

    /** Registers pause, step, stop and the prefab simulation */
    void RegisterRunCommands();

    /** Registers the startup scene and the builds */
    void RegisterProjectCommands();

    /** Registers the editor's restarts, with and without a build */
    void RegisterRestartCommands();

    /** Registers the Content Browser, panel and quit commands */
    void RegisterWindowCommands();

    /** Registers each command in the console by its id, and the console's select */
    void RegisterConsoleCommands();

    /** Runs the command Id with the console words Words, printing its result or error */
    void RunFromConsole(class MConsole& Console, FStringView Id, TArrayView<const FString> Words);

    /** Selects the entities named in Words, separated by commas, printing what was found */
    void SelectFromConsole(class MConsole& Console, TArrayView<const FString> Words);

    /** Runs the commands whose shortcuts were pressed. While the game has the keyboard, only the play controls listen */
    void RunShortcuts();

    /** Makes a keys.<command> setting for each command with keys, so people can change them; a changed value becomes the command's keys */
    void RegisterShortcutSettings();

    /** Opens the scene that -Scene names, or else the project's startup scene */
    void OpenFirstScene();

    /** Writes the open scene into the project file as its startup scene */
    TResult<FCommandResult> SetStartupScene();

    /**
     * Writes what the editor shows into the session file, then starts the editor again, which reopens it; with
     * bRebuild, builds the editor first. Fails while playing or with unsaved changes
     */
    TResult<FCommandResult> Restart(bool bRebuild);

    /** What the editor shows now: the documents, the selection and the views */
    [[nodiscard]] struct FEditorSession CaptureSession();

    /** Reopens what Session names: the scene, the prefab tabs, the active tab, the selection and the views */
    void RestoreSession(const struct FEditorSession& Session);

    /** Follows the running build: its errors go to the log, and its end to a notice */
    void UpdateBuild();

    /** Makes Started the latest build, with no errors or output yet */
    void TakeBuild(TUniquePtr<class MProjectBuildTask> Started);

    /** Logs the build's new whole lines of errors and warnings, keeping the first errors */
    void LogBuildOutput();

    /** Tells how the build that just ended went, or ends this editor when the new one has started */
    void FinishBuild();

    /**
     * Reopens the document Index when Changes touch its files and it has no unsaved changes, keeping the selection;
     * true when it reopened
     */
    bool ReopenChangedDocument(int32 Index, const TArray<struct FFileChange>& Changes);

    /** The entities of World with the lasting ids Ids, skipping those that are gone */
    [[nodiscard]] static TArray<MEntity> FindByIds(MWorld& World, TArrayView<const FEntityId> Ids);

    /**
     * Follows content files that other programs changed: new files become assets, documents without unsaved changes
     * reopen, and the scene's instances follow changed prefabs
     */
    void FollowContentChanges();

private: // Variables
    /** The log category of the editor */
    static constexpr FLogCategory LogEditor{"Editor"};

    /** The log category of the builds */
    static constexpr FLogCategory LogBuild{"Build"};

    /** The name of the project */
    FString ProjectName;

    /** Makes the game when Play starts */
    FCreateGameFunction CreateGame = nullptr;

    /** The scene the project starts in */
    FAssetId StartupScene;

    /** The application, from OnStart to OnShutdown */
    class MApplication* Application = nullptr;

    /** The commands */
    TUniquePtr<MCommands> Commands;

    /** The open documents, the scene first */
    TArray<TUniquePtr<class MEditorDocument>> Documents;

    /** The document that the panels show */
    int32 ActiveDocument = 0;

    /** Counts document switches, so a change of document can be told apart */
    uint64 ActivationCount = 0;

    /** The ids of the console commands that run registered commands */
    TArray<FString> ConsoleCommands;

    /** The game while it plays */
    TUniquePtr<class MGame> Game;

    /** True while the play world is paused */
    bool bPaused = false;

    /** True while a prefab's copy runs in the play world */
    bool bSimulatingPrefab = false;

    /** True while the view has left the game's camera */
    bool bEjected = false;

    /** The selected entities, the primary one last */
    TArray<MEntity> Selected;

    /** The selected Outliner folder */
    FString SelectedFolder;

    /** The numbers of the entities hidden in the editor's viewport */
    TArray<uint32> HiddenInEditor;

    /** How many times HiddenInEditor changed */
    uint32 HiddenChanges = 0;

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

    /** The Asset Viewer panel */
    TUniquePtr<class SAssetViewerPanel> AssetViewer;

    /** The History panel */
    TUniquePtr<class SHistoryPanel> History;

    /** The command palette */
    TUniquePtr<class SCommandPalette> Palette;

    /** The scene dialogs' state */
    FSceneDialogsData SceneDialogsData;

    /** The menu bar's and the status bar's state */
    FMainWindowData MainWindowData;

    /** What was loaded to picture assets */
    FAssetThumbnailData Thumbnails;

    /** The scene dialogs */
    TUniquePtr<class SSceneDialogs> SceneDialogs;

    /** The status bar */
    TUniquePtr<class SEditorStatusBar> StatusBar;

    /** The Commands panel */
    TUniquePtr<class SCommandsPanel> CommandsPanel;

    /** The Problems panel */
    TUniquePtr<class SProblemsPanel> ProblemsPanel;

    /** The Instances panel */
    TUniquePtr<class SPrefabInstancesPanel> PrefabInstancesPanel;

    /** The problems found last */
    TArray<FSceneProblem> Problems;

    /** The history's change count when the problems were found */
    uint64 ProblemsAt = UINT64_MAX;

    /** The frame when the problems were found */
    uint64 ProblemsFrame = 0;

    /** The Project Settings window */
    TUniquePtr<class SProjectSettingsPanel> ProjectSettings;

    /** The names of the keys settings */
    TArray<FString> ShortcutSettings;

    /** The last frame that held back the keys of the commands; unset when none has */
    TOptional<uint64> ShortcutsHeldFrame;

    /** The keys of the one command held back, or empty */
    FString HeldShortcut;

    /** The last frame that held back the command of HeldShortcut; unset when none has */
    TOptional<uint64> ShortcutHeldFrame;

    /** The latest build */
    TUniquePtr<class MProjectBuildTask> Build;

    /** True while a build runs that restarts the editor once it is done */
    bool bRestartAfterBuild = false;

    /** The configuration of Build and Build & Run */
    TSetting<FString> BuildConfiguration;

    /** The first lines of the latest build that report errors */
    TArray<FString> BuildErrors;

    /** The part of the latest build's output that is not a whole line yet */
    FString BuildLinePart;
};
