#pragma once

#include "Application/Objects/MApplicationClient.h"
#include "Assets/Types/FAssetId.h"
#include "Authoring/Commands/Objects/MAssetMentions.h"
#include "Authoring/Commands/Types/AuthoringCommandsTypes.h"
#include "Authoring/Transactions/Objects/MHistory.h"
#include "Core/Commands/Registries/MCommandRegistry.h"
#include "Core/CoreMinimal.h"
#include "EditorFramework/EditorContext/Interfaces/IEditorContext.h"
#include "EditorFramework/Panels/Objects/MViewDrag.h"
#include "Game/Types/FCreateGameFunction.h"

// The editor of a project: it edits documents through undoable commands and runs Play
class MEditor final : public MApplicationClient, public IEditorContext
{
public: // Variables
    /** The section of the keys.* settings, the shortcut keys; Project Settings gives it its own page */
    static constexpr FStringView ShortcutsSection = "Keyboard Shortcuts";

public: // Functions
    /** An editor for the project in the file InProjectFile, which players know as InProjectTitle. Play runs the game that InCreateGame makes */
    MEditor(FStringView InProjectFile, FStringView InProjectTitle, FCreateGameFunction InCreateGame);

    /** Checks that OnShutdown ran */
    ~MEditor() override;

    MEditor(const MEditor&) = delete;
    MEditor& operator=(const MEditor&) = delete;

    //~ Begin MApplicationClient
    void OnStart(class MApplication& InApplication) override;
    void OnFixedUpdate(class MApplication& InApplication, float FixedDeltaTime) override;
    void OnUpdate(class MApplication& InApplication, float DeltaTime) override;
    void OnRender(class MRenderer& Renderer) override;
    void OnWorldReset() override;
    bool OnCloseRequested(class MApplication& InApplication) override;

    /** A game that quits stops Play; the editor stays open */
    void OnQuitGame(class MApplication& InApplication, int32 ExitCode) override;
    void OnShutdown(class MApplication& InApplication) override;

    /** True while the open documents' worlds still make something the viewport will show */
    [[nodiscard]] bool IsLoading() const override;
    //~ End MApplicationClient

    /** Starts the game in a new play world; bSimulate runs it without the game's controls */
    void Play(bool bSimulate = false, TOptional<FVector> Start = {});

    /** Runs the active prefab's copy in the play world, with no game; Stop ends it */
    void SimulatePrefab();

    /** True while a prefab's copy runs in the play world */
    [[nodiscard]] bool IsSimulatingPrefab() const { return bSimulatingPrefab; }

    /** True while the game plays and the view has left the game's camera */
    [[nodiscard]] bool IsEjected() const { return Game.IsValid() && bEjected; }

    /** True while the viewport shows the game through its own camera, with its controls */
    [[nodiscard]] bool IsViewingGame() const { return Game.IsValid() && !bEjected; }

    /** Leaves the game's camera and mutes its controls, or takes them back */
    void SetEjected(bool bInEjected);

    /** True while the debug drawing is what was chosen for the running game's view, which lasts until it stops */
    [[nodiscard]] bool IsGameDebug() const { return bGameDebug; }

    /** Game time for each second of real time, the setting p.TimeScale */
    [[nodiscard]] float GetTimeScale() const;

    /** Sets the game's time scale for this run of the editor */
    void SetTimeScale(float Scale);

    /** Pauses the game, or lets it run again */
    void TogglePause();

    /** While paused, runs the game for one fixed step */
    void Step();

    /** Ends the game or the prefab's simulation and throws the play world away */
    void Stop();

    /** True while the play world shows, for the game or a prefab's simulation, paused or not */
    [[nodiscard]] bool IsPlaying() const override { return Game.IsValid() || bSimulatingPrefab; }

    /** True when nobody is there to answer a question: a command file runs, or another program runs a command */
    [[nodiscard]] bool IsUnattended() const;

    /** True while the open documents can change: no play world shows */
    [[nodiscard]] bool CanEdit() const { return !IsPlaying(); }

    /** True while the game is paused */
    [[nodiscard]] bool IsPaused() const { return bPaused; }

    /** The game while it plays, or null */
    [[nodiscard]] class MGame* GetGame() const { return Game.Get(); }

    /** The world the panels show: the play world while it runs, the edit world otherwise */
    [[nodiscard]] MWorld& GetShownWorld() override;

    /** The primary selected entity, the one picked last, or an invalid handle when nothing is selected */
    [[nodiscard]] FEntity GetSelection() const override;

    /** Every selected entity that still exists, the primary one last */
    [[nodiscard]] TArray<FEntity> GetSelectedEntities() const override;

    /** The asset whose tab hides the viewport; none otherwise */
    [[nodiscard]] FAssetId FindViewedAsset() const;

    /** The asset of the scene or prefab File, or null while it is untitled or not imported yet */
    [[nodiscard]] const struct FAssetEntry* FindDocumentAsset(const class MSceneDocument& File) const;

    /** True when Entity is one of the selected entities */
    [[nodiscard]] bool IsSelected(FEntity Entity) const override { return Entity.IsValid() && SelectedLookup.Contains(Entity); }

    /** Entity, or for a generated entity the nearest parent that is not generated */
    [[nodiscard]] static FEntity GetSelectable(FEntity Entity);

    /** Selects Entity alone, or nothing when invalid; a generated entity selects its real parent */
    void Select(FEntity Entity) override;

    /** Adds Entity to the selection as the primary one, or takes it out; for Ctrl-click */
    void ToggleSelected(FEntity Entity);

    /** Selects Entities, the last one primary; for Shift and a click over a range */
    void SelectMany(TArrayView<const FEntity> Entities);

    /** Selects the Outliner folder Folder instead of an entity */
    void SelectFolder(FStringView Folder) { SetSelection({}, Folder); }

    /** The selected Outliner folder, or empty */
    [[nodiscard]] const FString& GetSelectedFolder() const { return SelectedFolder; }

    /** A number that grows each time the selection changes, so a panel can follow it by comparing */
    [[nodiscard]] uint64 GetSelectionSerial() const { return SelectionSerial; }

    /** True when Entity, or one of its parents, is hidden in the editor's viewport */
    [[nodiscard]] bool IsHiddenInEditor(FEntity Entity) const;

    /** Hides Entity in the editor's viewport, or shows it again */
    void SetHiddenInEditor(FEntity Entity, bool bHidden);

    /** Hides these entities in the editor's viewport, and shows every other of the shown world */
    void HideOnly(TArrayView<const FEntity> Entities);

    /** True when the viewport cannot pick Entity, because it or one of its parents is locked */
    [[nodiscard]] bool IsLockedInEditor(FEntity Entity) const;

    /** Keeps the viewport from picking Entity, or lets it again */
    void SetLockedInEditor(FEntity Entity, bool bLocked);

    /** The entities that the viewport cannot pick */
    [[nodiscard]] const TSet<FEntity>& GetLockedInEditor() const { return LockedInEditor; }

    /** Selects what was selected before, or with bForward what was after; false when there is nothing */
    bool StepSelection(bool bForward);

    /** True when StepSelection has a selection to go to */
    [[nodiscard]] bool CanStepSelection(bool bForward) const { return !(bForward ? SelectedAfter : SelectedBefore).IsEmpty(); }

    /** How many times what the editor hides changed, so views know to look again */
    [[nodiscard]] uint32 GetHiddenChanges() const { return HiddenChanges; }

    /** Runs the command Id for a person; a failure goes to the log and a notice */
    TOptional<FCommandResult> RunCommand(FStringView Id, const FCommandArguments& Arguments = {}) override;

    /** The commands */
    [[nodiscard]] MCommandRegistry& GetCommands() const override { return *Commands; }

    /** The active document's undo history */
    [[nodiscard]] class MTransactions& GetTransactions() const override;

    /** The undo history of the tab in front */
    [[nodiscard]] class MHistory& GetHistory() const override;

    /** The undo history of the tab of Asset, or the active document's */
    [[nodiscard]] class MHistory& GetAssetHistory(FAssetId Asset) const override;

    /** Every undo history, the documents' first */
    [[nodiscard]] TArray<class MHistory*> GetHistories() const override;

    /** The file of the document that the panels show: the scene, or an open prefab */
    [[nodiscard]] class MSceneDocument& GetActiveFile() const;

    /** The scene, the first document, whichever document is active */
    [[nodiscard]] class MSceneDocument& GetSceneDocument() const;

    /** The mode that is on; empty while the viewport only selects and moves */
    [[nodiscard]] FName GetMode() const override { return Mode; }

    /** Turns the mode Id on, which opens its panel and ends the mode before it; empty selects again */
    void SetMode(FName Id) override;

    /** The tool that has the left button in the viewport; empty while the button selects */
    [[nodiscard]] FName GetViewTool() const override { return ViewTool; }

    /** Gives the left button in the viewport to the tool Id; empty selects again */
    void SetViewTool(FName Id) override;

    /** Has InDrag follow the mouse in the viewport until the left button goes up, as one step to undo that is called Title */
    void BeginDrag(FStringView Title, TUniquePtr<MViewDrag> InDrag) override;

    /** Moves the drag that goes on, if any, or ends it as Input says; true while it has the mouse */
    bool UpdateDrag(const FToolViewInput& Input);

    /** The open documents, the scene first */
    [[nodiscard]] TArray<class MEditorDocument*> GetDocuments() const override;

    /** The index of the document that the panels show */
    [[nodiscard]] int32 GetActiveDocument() const override { return ActiveDocument; }

    /** Shows the document Index in the panels and restores what was selected in it */
    void ActivateDocument(int32 Index) override;

    /** Opens the prefab file File in its own tab, or shows its tab; returns its entity count */
    TResult<int32> OpenPrefabDocument(FStringView File);

    /** Closes the prefab tab Index, losing what it did not save; the scene's tab does not close */
    void CloseDocument(int32 Index);

    /** A number that changes whenever the panels show another document, so views can follow */
    [[nodiscard]] uint64 GetDocumentSerial() const;

    /** The asset selected in the Content Browser, the last of several; none while it has no selection */
    [[nodiscard]] FAssetId GetBrowsedAsset() const override;

    /** True when the asset Id is selected in the Content Browser, alone or with others */
    [[nodiscard]] bool IsBrowsed(FAssetId Id) const;

    /** Reopens each prefab tab with no unsaved changes after its files changed beside it */
    void ReopenSavedPrefabs();

    /** Runs the command Id on the scene, whichever document is active */
    TOptional<FCommandResult> RunCommandInScene(FStringView Id, const FCommandArguments& Arguments = {});

    /** Makes new files in the content folder assets, so the Content Browser lists them */
    void OnSceneFilesAdded();

    /** Adds an entity with a transform to the shown world at Location and selects it */
    FEntity AddEntity(const FVector& Location);

    /** The world point at the middle of the viewport, where new entities go */
    [[nodiscard]] FVector GetViewCenter() const;

    /** Brings Details to the front with its menu of components to add open */
    void OpenAddComponentMenu();

    /** The name of the project, as its files have it */
    [[nodiscard]] const FString& GetProjectName() const { return ProjectName; }

    /** The name of the project for people, which can have spaces */
    [[nodiscard]] const FString& GetProjectTitle() const { return ProjectTitle; }

    /** The tool ToolType found by its ToolId; null before the tools are made */
    template <typename ToolType>
    [[nodiscard]] ToolType* FindTool() const
    {
        return static_cast<ToolType*>(FindToolById(ToolType::ToolId));
    }

    /** The tool ToolType, which must be there: made before the caller, and not yet gone */
    template <typename ToolType>
    [[nodiscard]] ToolType& GetTool() const
    {
        ToolType* const Tool = FindTool<ToolType>();
        ENGINE_CHECKF(Tool != nullptr, "The editor tool {} is not there", ToolType::ToolId.GetText());
        return *Tool;
    }

    /** The tools, in the order they were registered */
    [[nodiscard]] const TArray<TUniquePtr<class MEditorTool>>& GetTools() const { return Tools; }

    /** What Tool's mode does with the viewport, while that mode is on; none otherwise */
    [[nodiscard]] class MEditorMode* FindActiveMode(class MEditorTool& Tool) const;

    /** The application; valid from OnStart to OnShutdown */
    [[nodiscard]] class MApplication& GetApplication() const override;

    /** The session's debug drawing, which also holds the view modes; null without one */
    [[nodiscard]] class SDebugDrawSubsystem* GetDebugDraw() const;

    /** The project file */
    [[nodiscard]] const FString& GetProjectFile() const { return ProjectFile; }

    /** What a property grid needs to show assets, pieces and lists */
    [[nodiscard]] struct FPropertyGridContext MakeGridContext() override;

    /** What the authoring commands use, for tools that read references outside a command */
    [[nodiscard]] const FAuthoringCommandContext& GetAuthoringContext() const override { return AuthoringContext; }

private: // Functions
    /** Selects Entities, the last one primary, or the folder Folder */
    void SetSelection(TArray<FEntity> Entities, FStringView Folder);

    /** Keeps the mode and its panel together: opening the panel turns the mode on, closing it ends the mode */
    void UpdateMode();

    /** Remembers the selection in the active document; not while playing */
    void KeepSelection();

    /** Selects again what the active document remembers, in the world that the panels show */
    void ShowKeptSelection();

    /** Fills the play world, made fresh, with copies of the objects of World */
    void CopyIntoPlayWorld(MWorld& World);

    /** Makes each registered tool, in registration order */
    void CreateTools();

    /** Gives the game's view its own debug drawing, with nothing on at first, and the editor's view its own back */
    void SwapDebugDrawing();

    /** Destroys the tools in reverse registration order */
    void DestroyTools();

    /** The tool registered as Id, or null */
    [[nodiscard]] class MEditorTool* FindToolById(FName Id) const;

    /** Follows -RestoreSession and -Play */
    void ReadCommandLine();

    /** A new empty document */
    [[nodiscard]] TUniquePtr<class MEditorDocument> MakeDocument() const;

    /** True when any open document has unsaved changes */
    [[nodiscard]] bool HasUnsavedChanges() const;

    /** Registers the editor's commands, and each command in the console */
    void RegisterCommands();

    /** What the authoring commands need from the editor; edits only while CanEdit */
    [[nodiscard]] FAuthoringCommandContext MakeAuthoringContext();

    /** Registers undo and redo */
    void RegisterEditCommands();

    /** Registers Play, Free the View and the game speed */
    void RegisterPlayCommands();

    /** Registers pause, step, stop and the prefab simulation */
    void RegisterRunCommands();

    /** Registers the startup scene */
    void RegisterProjectCommands();

    /** Registers the editor's restarts, with and without a build */
    void RegisterRestartCommands();

    /** Registers Close Tab and Next Tab */
    void RegisterWindowCommands();

    /** Registers a command for each mode, with the keys Alt 1 to Alt 9 */
    void RegisterModeCommands();

    /** Registers the console's select */
    void RegisterConsoleCommands();

    /** Takes back the last change of the active document, for edit.undo */
    TResult<FCommandResult> RunUndo(const FCommandArguments& Arguments);

    /** Makes the last undone change of the active document again, for edit.redo */
    TResult<FCommandResult> RunRedo();

    /** Plays the game as simulate and here of Arguments say, for play.start */
    TResult<FCommandResult> RunPlay(const FCommandArguments& Arguments);

    /** Leaves the game's camera or takes it back, for play.eject */
    TResult<FCommandResult> RunEject();

    /** Sets the time scale to scale of Arguments, from 0 to 10, for play.timeScale */
    TResult<FCommandResult> RunTimeScale(const FCommandArguments& Arguments);

    /** Pauses the game or lets it run again, for play.pause */
    TResult<FCommandResult> RunPause(const FCommandArguments& Arguments);

    /** Runs a copy of the open prefab, for prefab.simulate */
    TResult<FCommandResult> RunSimulatePrefab();

    /** view.nextTab */
    [[nodiscard]] TResult<FCommandResult> RunNextTab();

    /** Runs as many fixed steps of the paused game as frames of Arguments says, for play.step */
    TResult<FCommandResult> RunStep(const FCommandArguments& Arguments);

    /** Runs the commands whose shortcuts were pressed; while the game has keys, only play controls */
    void RunShortcuts();

    /** Makes a keys.<command> setting for each command with keys, so people can change them */
    void RegisterShortcutSettings();

    /** Opens the scene that -Scene names, or else the project's startup scene */
    void OpenFirstScene();

    /** Writes the open scene into the project file as its startup scene */
    TResult<FCommandResult> SetStartupScene();

    /** Saves every open document, as the next editor reads the files */
    TResult<void> SaveBeforeRestart();

    /** Saves everything, writes the session file, then restarts the editor; fails while playing */
    TResult<FCommandResult> Restart(bool bRebuild);

    /** Reopens document Index when Changes touch its files and it has no unsaved changes */
    bool ReopenChangedDocument(int32 Index, const TArray<struct FFileChange>& Changes);

    /** The entities of World with the lasting ids Ids, skipping those that are gone */
    [[nodiscard]] static TArray<FEntity> FindByIds(MWorld& World, TArrayView<const FEntityId> Ids);

    /** Follows content files other programs changed: new files become assets */
    void FollowContentChanges();

    /** Makes every document's instances take the new values of the changed prefabs */
    void FollowChangedPrefabs();

    /** Ends the drag that goes on, if any: keeps what it did, as one step to undo, or takes it back */
    void EndDrag(bool bKeep);

private: // Variables
    /** The log category of the editor */
    static constexpr FLogCategory LogEditor = FLogCategory("Editor");

    /** The project file */
    FString ProjectFile;

    /** The name of the project, as its files have it */
    FString ProjectName;

    /** The name of the project for people */
    FString ProjectTitle;

    /** Makes the game when Play starts */
    FCreateGameFunction CreateGame = nullptr;

    /** The application, from OnStart to OnShutdown */
    class MApplication* Application = nullptr;

    /** The application's commands, from OnStart to OnShutdown */
    MCommandRegistry* Commands = nullptr;

    /** The drag that goes on in the viewport; null for none */
    TUniquePtr<MViewDrag> Drag;

    /** The history that has its open step; null for none */
    class MTransactions* DragTransactions = nullptr;

    /** True when the viewport moved the drag since the last frame */
    bool bDragMoved = false;

    /** What the authoring commands use, from the moment they are registered to OnShutdown */
    FAuthoringCommandContext AuthoringContext;

    /** What the asset commands changed, for undoing it in the Content Browser */
    MHistory FileHistory;

    /** Which assets each asset's files name, for the lists of what uses an asset */
    MAssetMentions AssetMentions;

    /** The open documents, the scene first */
    TArray<TUniquePtr<class MEditorDocument>> Documents;

    /** The document that the panels show */
    int32 ActiveDocument = 0;

    /** The mode that is on; empty for none */
    FName Mode;

    /** The tool that has the left button in the viewport; empty for none */
    FName ViewTool;

    /** Counts document switches, so a change of document can be told apart */
    uint64 ActivationCount = 0;

    /** How often the scene's tab had opened a scene when it was last looked at */
    uint64 SeenOpenCount = 0;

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

    /** True while the debug drawing shows what was chosen for the game's own view, not for the editor's */
    bool bGameDebug = false;

    /** The debug drawing of the view that does not show now: the names that are on, joined by commas, and the view mode */
    FString OtherDebugShown;
    FString OtherDebugMode;

    /** The selected entities, the primary one last */
    TArray<FEntity> Selected;

    /** The same entities, to ask fast whether one is selected */
    TSet<FEntity> SelectedLookup;

    /** The selected Outliner folder */
    FString SelectedFolder;

    /** How many times the selection changed */
    uint64 SelectionSerial = 0;

    /** The earlier selections, the latest last */
    TArray<TArray<FEntity>> SelectedBefore;

    /** The selections that were stepped back from, the next one last */
    TArray<TArray<FEntity>> SelectedAfter;

    /** The entities that the viewport cannot pick */
    TSet<FEntity> LockedInEditor;

    /** The entities hidden in the editor's viewport */
    TSet<FEntity> HiddenInEditor;

    /** How many times HiddenInEditor changed */
    uint32 HiddenChanges = 0;

    /** The tools, made from their registered descs in registration order */
    TArray<TUniquePtr<class MEditorTool>> Tools;

    /** The id of each tool, at the same index as Tools */
    TArray<FName> ToolIds;

    /** The names of the keys settings */
    TArray<FString> ShortcutSettings;
};
