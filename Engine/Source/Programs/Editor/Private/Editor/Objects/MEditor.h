#pragma once

#include "Application/Objects/MApplicationClient.h"
#include "Assets/Types/FAssetId.h"
#include "Authoring/Commands/Objects/MAssetMentions.h"
#include "Authoring/Commands/Types/AuthoringCommandsTypes.h"
#include "Authoring/Transactions/Objects/MHistory.h"
#include "Core/Commands/Registries/MCommandRegistry.h"
#include "Core/CoreMinimal.h"
#include "Editor/Objects/MEditorMarks.h"
#include "Editor/Objects/MEditorPlay.h"
#include "Editor/Objects/MEditorSelection.h"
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
    void OnAway(class MApplication& InApplication, bool bAway) override;
    bool OnCloseRequested(class MApplication& InApplication) override;

    /** A game that quits stops Play; the editor stays open */
    void OnQuitGame(class MApplication& InApplication, int32 ExitCode) override;
    void OnShutdown(class MApplication& InApplication) override;

    /** True while the open documents' worlds still make something the viewport will show */
    [[nodiscard]] bool IsLoading() const override;
    //~ End MApplicationClient

    /** The game that plays, or the prefab that runs, and what starts and ends them */
    [[nodiscard]] MEditorPlay& GetPlay() { return Play; }
    [[nodiscard]] const MEditorPlay& GetPlay() const { return Play; }

    /** A new game of the project, which has not started */
    [[nodiscard]] TUniquePtr<class MGame> MakeGame() const;

    /** True while the play world shows, for the game or a prefab's simulation, paused or not */
    [[nodiscard]] bool IsPlaying() const override { return Play.IsPlaying(); }

    /** True when nobody is there to answer a question: a command file runs, or another program runs a command */
    [[nodiscard]] bool IsUnattended() const;

    /** True while the open documents can change: no play world shows */
    [[nodiscard]] bool CanEdit() const { return !IsPlaying(); }

    /** The world the panels show: the play world while it runs, the edit world otherwise */
    [[nodiscard]] MWorld& GetShownWorld() override;

    /** What is selected: entities, or a folder of the Outliner */
    [[nodiscard]] MEditorSelection& GetSelected() { return Selected; }
    [[nodiscard]] const MEditorSelection& GetSelected() const { return Selected; }

    /** What the viewport hides, and what it cannot pick */
    [[nodiscard]] MEditorMarks& GetMarks() { return Marks; }
    [[nodiscard]] const MEditorMarks& GetMarks() const { return Marks; }

    /** The primary selected entity, the one picked last, or an invalid handle when nothing is selected */
    [[nodiscard]] FEntity GetSelection() const override { return Selected.GetPrimary(); }

    /** Every selected entity that still exists, the primary one last */
    [[nodiscard]] TArray<FEntity> GetSelectedEntities() const override { return Selected.GetEntities(); }

    /** True when Entity is one of the selected entities */
    [[nodiscard]] bool IsSelected(FEntity Entity) const override { return Selected.Contains(Entity); }

    /** Selects Entity alone, or nothing when invalid; a generated entity selects its real parent */
    void Select(FEntity Entity) override { Selected.Select(Entity); }

    /** Remembers the selection in the active document; not while playing */
    void KeepSelection();

    /** Selects again what the active document remembers, in the world that the panels show */
    void ShowKeptSelection();

    /** The asset whose tab hides the viewport; none otherwise */
    [[nodiscard]] FAssetId FindViewedAsset() const;

    /** The asset of the scene or prefab File, or null while it is untitled or not imported yet */
    [[nodiscard]] const struct FAssetEntry* FindDocumentAsset(const class MSceneDocument& File) const;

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

    /** Ends the drag that goes on, if any: keeps what it did, as one step to undo, or takes it back */
    void EndDrag(bool bKeep);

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
    /** Brings the viewport to the front when something else covers it, as a new selection is edited there */
    void ShowSelection();

    /** Keeps the mode and its panel together: opening the panel turns the mode on, closing it ends the mode */
    void UpdateMode();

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

    /** What the authoring commands need from the editor; edits only while CanEdit */
    [[nodiscard]] FAuthoringCommandContext MakeAuthoringContext();

    /** Registers undo and redo */
    void RegisterEditCommands();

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

    /** view.nextTab */
    [[nodiscard]] TResult<FCommandResult> RunNextTab();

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

    /** The game that plays, or the prefab that runs */
    MEditorPlay Play;

    /** What is selected */
    MEditorSelection Selected;

    /** What the viewport hides and cannot pick */
    MEditorMarks Marks;

    /** The tools, made from their registered descs in registration order */
    TArray<TUniquePtr<class MEditorTool>> Tools;

    /** The id of each tool, at the same index as Tools */
    TArray<FName> ToolIds;

    /** The names of the keys settings */
    TArray<FString> ShortcutSettings;
};
