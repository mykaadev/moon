#pragma once

#include "Application/MApplicationClient.h"
#include "Assets/FAssetId.h"
#include "Commands/AuthoringCommandsTypes.h"
#include "Commands/MCommands.h"
#include "CoreMinimal.h"
#include "EditorContext/MEditorContext.h"
#include "GameProgram.h"
#include "Settings/MSettings.h"
#include "World/MWorld.h"

// The editor of a project: it edits the open documents through undoable commands, and Play
// runs the game in a play world of its own, shown in the viewport, which Stop throws away
class MEditor final : public MApplicationClient, public MEditorContext
{
public: // Variables
    /** The section of the keys.* settings, the shortcut keys; Project Settings gives it its own page */
    static constexpr FStringView ShortcutsSection = "Keyboard Shortcuts";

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
    void OnWorldReset() override;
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

    /** True while the open documents can change: no play world shows */
    [[nodiscard]] bool CanEdit() const { return !IsPlaying(); }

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

    /** Shows the document Index in the panels: the commands work on it, and what was selected in it is selected again */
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

    /** The asset selected in the Content Browser, the last of several; none while it has no selection */
    [[nodiscard]] FAssetId GetBrowsedAsset() const;

    /** True when the asset Id is selected in the Content Browser, alone or with others */
    [[nodiscard]] bool IsBrowsed(FAssetId Id) const;

    /** Reopens each prefab tab that has no unsaved changes, after its files changed beside it, such as by prefab.apply */
    void ReopenSavedPrefabs();

    /** Runs the command Id on the scene, whichever document is active, such as for a prefab's instances */
    TOptional<FCommandResult> RunCommandInScene(FStringView Id, const MCommandArguments& Arguments = {});

    /** Makes new files in the content folder assets, such as a scene just saved, so the Content Browser lists them */
    void OnSceneFilesAdded();

    /**
     * Adds an entity with a transform to the shown world at Location, and selects it: with entity.create while editing,
     * at once while playing
     */
    MEntity AddEntity(const FVector& Location);

    /** The world point at the middle of the viewport, where new entities go */
    [[nodiscard]] FVector GetViewCenter() const;

    /** Destroys the selected entity and its children: with entity.delete while editing, at once while playing */
    void DestroySelection();

    /** Brings Details to the front with its menu of components to add open */
    void OpenAddComponentMenu();

    /** The name of the project */
    [[nodiscard]] const FString& GetProjectName() const { return ProjectName; }

    /** The tool ToolType, one of the registered tools, found by its ToolId; null before the tools are made, and while
     *  they go for the ones gone and the one going */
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

    /** The application; valid from OnStart to OnShutdown */
    [[nodiscard]] class MApplication& GetApplication() const override;

    /** The session's debug drawing, which also holds the view modes; null without one */
    [[nodiscard]] class MDebugDraw* GetDebugDraw() const;

    /** The project file */
    [[nodiscard]] FString GetProjectFile() const;

    /** What the authoring commands use, for tools that read references outside a command; filled before the first frame */
    [[nodiscard]] const FAuthoringCommandContext& GetAuthoringContext() const { return AuthoringContext; }

private: // Functions
    /** Selects Entities, the last one primary, or the folder Folder; counts a change when it differs from before */
    void SetSelection(TArray<MEntity> Entities, FStringView Folder);

    /** Remembers the selection in the active document, until its tab shows again or Stop; not while playing */
    void KeepSelection();

    /** Selects again what the active document remembers, in the world that the panels show */
    void ShowKeptSelection();

    /** Fills the play world, made fresh, with copies of the objects of World */
    void CopyIntoPlayWorld(MWorld& World);

    /** Makes each registered tool, in registration order */
    void CreateTools();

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

    /** What the authoring commands need from the editor. They work on the scene and the open prefabs, change them only
     *  while CanEdit, and start from the selection and the middle of the view */
    [[nodiscard]] FAuthoringCommandContext MakeAuthoringContext();

    /** Registers undo, redo and the command palette */
    void RegisterEditCommands();

    /** Registers Play, Eject and the time scale */
    void RegisterPlayCommands();

    /** Registers pause, step, stop and the prefab simulation */
    void RegisterRunCommands();

    /** Registers the startup scene */
    void RegisterProjectCommands();

    /** Registers the editor's restarts, with and without a build */
    void RegisterRestartCommands();

    /** Registers the commands that find assets: the Content Browser, opening, browsing to one and copying its id */
    void RegisterAssetCommands();

    /** Registers the panel, layout, tab and quit commands */
    void RegisterWindowCommands();

    /** Registers each command in the console by its id, and the console's select */
    void RegisterConsoleCommands();

    /** Takes back the last change of the active document, for edit.undo */
    TResult<FCommandResult> RunUndo();

    /** Makes the last undone change of the active document again, for edit.redo */
    TResult<FCommandResult> RunRedo();

    /** Plays the game as simulate and here of Arguments say, for play.start */
    TResult<FCommandResult> RunPlay(const MCommandArguments& Arguments);

    /** Leaves the game's camera or takes it back, for play.eject */
    TResult<FCommandResult> RunEject();

    /** Sets the time scale to scale of Arguments, from 0 to 10, for play.timeScale */
    TResult<FCommandResult> RunTimeScale(const MCommandArguments& Arguments);

    /** Pauses the game or lets it run again, for play.pause */
    TResult<FCommandResult> RunPause();

    /** Runs a copy of the open prefab, for prefab.simulate */
    TResult<FCommandResult> RunSimulatePrefab();

    /** Brings the Content Browser to the front, or closes it when it is there, for content.toggle */
    TResult<FCommandResult> RunToggleContent();

    /** Opens asset of Arguments where it is edited, for asset.open */
    TResult<FCommandResult> RunOpenAsset(const MCommandArguments& Arguments);

    /** Shows asset of Arguments, or the one in front, in the Content Browser, for content.browse */
    TResult<FCommandResult> RunBrowse(const MCommandArguments& Arguments);

    /** Puts the id of asset of Arguments, or of the browsed one, on the clipboard, for asset.copyid */
    TResult<FCommandResult> RunCopyAssetId(const MCommandArguments& Arguments);

    /** Brings panel of Arguments to the front, for panel.show */
    TResult<FCommandResult> RunShowPanel(const MCommandArguments& Arguments);

    /** Fails when a layout preset of the editor names a panel that is not registered, for layout.check */
    TResult<FCommandResult> RunCheckLayouts();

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

    /** Saves every open document, as the editor that starts next reads the files. Fails for a scene without a name */
    TResult<void> SaveBeforeRestart();

    /**
     * Saves everything, writes what the editor shows into the session file, then starts the editor again, which reopens
     * it; with bRebuild, builds the editor first. Fails while playing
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
     * Follows content files that other programs changed: new files become assets, and documents without unsaved
     * changes reopen
     */
    void FollowContentChanges();

    /** Makes every document's instances take the new values of the prefabs whose files changed, and keep their own */
    void FollowChangedPrefabs();

private: // Variables
    /** The log category of the editor */
    static constexpr FLogCategory LogEditor = FLogCategory("Editor");

    /** The name of the project */
    FString ProjectName;

    /** Makes the game when Play starts */
    FCreateGameFunction CreateGame = nullptr;

    /** The application, from OnStart to OnShutdown */
    class MApplication* Application = nullptr;

    /** The application's commands, from OnStart to OnShutdown */
    MCommands* Commands = nullptr;

    /** What the authoring commands use, from the moment they are registered to OnShutdown */
    FAuthoringCommandContext AuthoringContext;

    /** What the asset commands changed, for undoing it in the Content Browser */
    FAssetHistory AssetHistory;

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

    /** The tools, made from their registered descs in registration order */
    TArray<TUniquePtr<class MEditorTool>> Tools;

    /** The id of each tool, at the same index as Tools */
    TArray<FName> ToolIds;

    /** The names of the keys settings */
    TArray<FString> ShortcutSettings;
};
