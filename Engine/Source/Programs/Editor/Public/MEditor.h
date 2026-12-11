#pragma once

#include "Application/MApplicationClient.h"
#include "Assets/FAssetId.h"
#include "Builds/Data/FEditorBuildData.h"
#include "Commands/MCommands.h"
#include "Common/Data/FAssetThumbnailData.h"
#include "CoreMinimal.h"
#include "EditorContext/MEditorContext.h"
#include "GameProgram.h"
#include "MainWindow/Data/FMainWindowData.h"
#include "ProblemsPanel/Data/FProblemsData.h"
#include "SceneDialogs/Data/FSceneDialogsData.h"
#include "Scripts/Data/FEditorScriptData.h"
#include "Settings/MSettings.h"
#include "Tasks/Data/FEditorTaskData.h"
#include "World/MWorld.h"

// The editor of a project: it edits the open documents through undoable commands, and Play
// runs the game in a play world of its own, shown in the viewport, which Stop throws away
class MEditor final : public MApplicationClient, public MEditorContext
{
public: // Functions
    /** An editor for the project ProjectName, which plays the game that InCreateGame makes */
    MEditor(FStringView InProjectName, FCreateGameFunction InCreateGame);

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
    [[nodiscard]] bool IsPlaying() const override { return Game.IsValid() || bSimulatingPrefab; }

    /** True while the game is paused */
    [[nodiscard]] bool IsPaused() const { return bPaused; }

    /** The game while it plays, or null */
    [[nodiscard]] class MGame* GetGame() const { return Game.Get(); }

    /** The world the panels show: the play world while it runs, the edit world otherwise */
    [[nodiscard]] MWorld& GetShownWorld() override;

    /** The primary selected entity, the one picked last, or an invalid handle when nothing is selected */
    [[nodiscard]] MEntity GetSelection() const override;

    /** Every selected entity that still exists, the primary one last */
    [[nodiscard]] TArray<MEntity> GetSelectedEntities() const override;

    /** The asset the Asset Viewer shows while it is in front and hides the viewport; none otherwise or once it is gone */
    [[nodiscard]] FAssetId FindViewedAsset() const;

    /**
     * The asset Browse to Asset shows when none is named: the Asset Viewer's while it hides the viewport, else the
     * selected entity's, else the open prefab's with nothing selected; the reason when there is none
     */
    [[nodiscard]] TResult<FAssetId> FindBrowseTarget() const;

    /** The asset of the scene or prefab File, or null while it is untitled or not imported yet */
    [[nodiscard]] const struct FAssetEntry* FindDocumentAsset(const class MSceneDocument& File) const;

    /** True when Entity is one of the selected entities */
    [[nodiscard]] bool IsSelected(MEntity Entity) const override { return Entity.IsValid() && Selected.Contains(Entity); }

    /** Entity, or for a generated entity the nearest parent that is not generated; invalid when there is none */
    [[nodiscard]] static MEntity GetSelectable(MEntity Entity);

    /** Selects Entity alone, or nothing when it is invalid; a generated entity selects the nearest parent that is not generated */
    void Select(MEntity Entity) override;

    /** Adds Entity to the selection as the primary one, or takes it out when it is selected; for Ctrl and a click */
    void ToggleSelected(MEntity Entity);

    /** Selects Entities, the last one primary; for Shift and a click over a range */
    void SelectMany(TArrayView<const MEntity> Entities);

    /** Selects the Outliner folder Folder instead of an entity */
    void SelectFolder(FStringView Folder) { SetSelection({}, Folder); }

    /** The selected Outliner folder, or empty */
    [[nodiscard]] const FString& GetSelectedFolder() const { return SelectedFolder; }

    /** A number that grows each time the selection changes, so a panel can follow it by comparing */
    [[nodiscard]] uint64 GetSelectionSerial() const { return SelectionSerial; }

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
    TOptional<FCommandResult> RunCommand(FStringView Id, const MCommandArguments& Arguments = {}) override;

    /** The commands */
    [[nodiscard]] MCommands& GetCommands() const override { return *Commands; }

    /** The active document's undo history */
    [[nodiscard]] class MTransactions& GetTransactions() const override;

    /** The file of the document that the panels show: the scene, or an open prefab */
    [[nodiscard]] class MSceneDocument& GetActiveFile() const;

    /** The scene, the first document, which Play runs and the scene dialogs open and save, whichever document is active */
    [[nodiscard]] class MSceneDocument& GetSceneDocument() const;

    /** The open documents, the scene first */
    [[nodiscard]] TArray<class MEditorDocument*> GetDocuments() const override;

    /** The index of the document that the panels show */
    [[nodiscard]] int32 GetActiveDocument() const override { return ActiveDocument; }

    /** Shows the document Index in the panels: the commands work on it, and the selection starts empty */
    void ActivateDocument(int32 Index);

    /**
     * Opens the prefab file File, such as .../Prefabs/Ship/Ship.prefab, in a tab of its own, or shows its tab when it
     * is open. Returns how many entities it has
     */
    TResult<int32> OpenPrefabDocument(FStringView File);

    /** Closes the prefab tab Index, losing what it did not save; the scene's tab does not close */
    void CloseDocument(int32 Index);

    /** A number that changes whenever the panels show another document or the document reopens, so views can follow */
    [[nodiscard]] uint64 GetDocumentSerial() const;

    /** The asset selected in the Content Browser; none while it has no selection */
    [[nodiscard]] FAssetId GetBrowsedAsset() const;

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

    /** The problems of the edit world as found last */
    [[nodiscard]] FProblemsData& GetProblemsData() { return ProblemsData; }

    /** The builds: the latest one, its configuration and its errors */
    [[nodiscard]] FEditorBuildData& GetBuildData() { return BuildData; }

    /** The builds, to read: the latest one, its configuration and its errors */
    [[nodiscard]] const FEditorBuildData& GetBuildData() const { return BuildData; }

    /** The command file that runs, written by its library */
    [[nodiscard]] FEditorScriptData& GetScriptData() { return ScriptData; }

    /** The command file that runs */
    [[nodiscard]] const FEditorScriptData& GetScriptData() const { return ScriptData; }

    /** The background tasks, written by their library */
    [[nodiscard]] FEditorTaskData& GetTaskData() { return TaskData; }

    /** The background tasks */
    [[nodiscard]] const FEditorTaskData& GetTaskData() const { return TaskData; }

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

    /** Brings Details to the front with its menu of components to add open */
    void OpenAddComponentMenu();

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

    /** The Viewport panel */
    [[nodiscard]] class SViewportPanel& GetViewport() const { return *Viewport; }

    /** The application; valid from OnStart to OnShutdown */
    [[nodiscard]] class MApplication& GetApplication() const override;

    /** The session's debug drawing, which also holds the view modes; null without one */
    [[nodiscard]] class MDebugDraw* GetDebugDraw() const;

    /** The project file */
    [[nodiscard]] FString GetProjectFile() const;

    /** What the asset commands use: the registry, the open scene, the components and the project file */
    [[nodiscard]] struct FAssetCommandContext GetAssetContext();

private: // Functions
    /** Selects Entities, the last one primary, or the folder Folder; counts a change when it differs from before */
    void SetSelection(TArray<MEntity> Entities, FStringView Folder);

    /** Fills the play world, made fresh, with copies of the objects of World */
    void CopyIntoPlayWorld(MWorld& World);

    /** Makes the bars and the palette, then makes and starts the panels */
    void CreatePanels();

    /** Adds Panel to the panels, and returns it */
    template <typename PanelType>
    PanelType* AddPanel(TUniquePtr<PanelType> Panel);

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

    /** Registers every authoring command: the scene, world, asset and prefab ones */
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

    /** The name of the project */
    FString ProjectName;

    /** Makes the game when Play starts */
    FCreateGameFunction CreateGame = nullptr;

    /** The application, from OnStart to OnShutdown */
    class MApplication* Application = nullptr;

    /** The application's commands, from OnStart to OnShutdown */
    MCommands* Commands = nullptr;

    /** The open documents, the scene first */
    TArray<TUniquePtr<class MEditorDocument>> Documents;

    /** The document that the panels show */
    int32 ActiveDocument = 0;

    /** Counts document switches, so a change of document can be told apart */
    uint64 ActivationCount = 0;

    /** The ids of the console commands that run registered commands */
    TArray<FString> ConsoleCommands;

    /** The ids of the commands the modules registered before the editor started, which outlive it */
    TArray<FString> ModuleCommands;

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

    /** How many times the selection changed */
    uint64 SelectionSerial = 0;

    /** The numbers of the entities hidden in the editor's viewport */
    TArray<uint32> HiddenInEditor;

    /** How many times HiddenInEditor changed */
    uint32 HiddenChanges = 0;

    /** The menu bar with the play controls */
    TUniquePtr<class SEditorToolbar> Toolbar;

    /** The panels, in the order they start and the Window menu lists them */
    TArray<TUniquePtr<class SEditorPanel>> Panels;

    /** The Viewport panel, one of the panels */
    class SViewportPanel* Viewport = nullptr;

    /** The Details panel, one of the panels */
    class SDetailsPanel* Details = nullptr;

    /** The Content Browser panel, one of the panels */
    class SContentBrowserPanel* ContentBrowser = nullptr;

    /** The Asset Viewer panel, one of the panels */
    class SAssetViewerPanel* AssetViewer = nullptr;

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

    /** The problems of the edit world as found last */
    FProblemsData ProblemsData;

    /** The names of the keys settings */
    TArray<FString> ShortcutSettings;

    /** The last frame that held back the keys of the commands; unset when none has */
    TOptional<uint64> ShortcutsHeldFrame;

    /** The keys of the one command held back, or empty */
    FString HeldShortcut;

    /** The last frame that held back the command of HeldShortcut; unset when none has */
    TOptional<uint64> ShortcutHeldFrame;

    /** The builds */
    FEditorBuildData BuildData;

    /** The command file that runs */
    FEditorScriptData ScriptData;

    /** The background tasks */
    FEditorTaskData TaskData;
};
