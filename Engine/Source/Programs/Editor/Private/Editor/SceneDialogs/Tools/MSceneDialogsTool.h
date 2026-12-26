#pragma once

#include "Core/CoreMinimal.h"
#include "Editor/SceneDialogs/Types/FSceneDialogsData.h"
#include "Editor/SceneDialogs/Widgets/WSceneDialogsWidget.h"
#include "EditorFramework/Panels/Tools/MEditorTool.h"

// The editor's scene dialogs as a tool: it holds their state and draws the open one each frame
class MSceneDialogsTool final : public MEditorTool
{
public: // Functions
    /** The tool's id */
    static constexpr FName ToolId = FName("Editor.SceneDialogs");

    /** The scene dialogs of InEditor */
    explicit MSceneDialogsTool(class MEditor& InEditor);

    /** Draws the open dialog, each frame */
    void DrawOverlay() override;

    /** The id of the "Save changes before closing?" dialog */
    static constexpr FStringView SavePromptId = "Scene.SavePrompt";

    /** The id of the Save Scene As dialog */
    static constexpr FStringView SaveAsDialogId = "Scene.SaveAs";

    /** The id of the Open Scene dialog */
    static constexpr FStringView OpenDialogId = "Scene.Open";

    /** The id of the "Changed on disk" dialog */
    static constexpr FStringView ConflictPromptId = "Scene.ConflictPrompt";

    /** Starts a new scene, after asking when the open scene has unsaved changes, or an error when it needs an answer and nobody is there */
    TResult<void> New();

    /** Opens the scene Reference, after asking when the open scene has unsaved changes, or an error when it needs an answer and nobody is there */
    TResult<void> Open(FStringView Reference);

    /** Quits the editor, after asking when the open scene has unsaved changes, or an error when it needs an answer and nobody is there */
    TResult<void> Quit();

    /** Closes the prefab tab Index, after asking when it has unsaved changes, or an error when it needs an answer and nobody is there */
    TResult<void> CloseTab(int32 Index);

    /** Shows the Open Scene dialog, with the first scene chosen */
    void ShowOpen();

    /** Saves the scene, or asks for a name or which changes to keep; then does what waited for it */
    void SaveAll();

    /** Saves this editor's changes over the ones that other programs made */
    void SaveOver();

    /** Reopens documents other programs changed, saves the others, then does what waited */
    void TakeFromDisk();

    /** The documents and objects that both this editor and another program changed */
    [[nodiscard]] const FUnsavedSummary& GetConflicts();

    /** Shows the Save Scene As dialog, with a name to start from */
    void ShowSaveAs();

    /** The dialog to open in this frame, once, or empty */
    [[nodiscard]] FString TakeDialogToOpen();

    /** What the waiting action would lose: the unsaved objects of each document that it closes */
    [[nodiscard]] FUnsavedSummary DescribeUnsaved();

    /** Throws the unsaved changes away and does what waited */
    void Discard();

    /** Forgets what waited, as Cancel does */
    void Cancel();

    /** The name typed in Save Scene As */
    [[nodiscard]] const FString& GetName();

    /** Keeps the name typed in Save Scene As */
    void SetName(FStringView Name);

    /** Whether the typed name can be used, and what the line under the field says */
    [[nodiscard]] FSceneNameCheck CheckName();

    /** Saves the scene under the typed name, and the rest when Save All asked; then does what waited */
    void ConfirmSaveAs();

    /** The project's scenes, sorted by path, with the open one marked, also while a prefab is in front */
    [[nodiscard]] TArray<FSceneChoice> GetScenes();

    /** The scene chosen in Open Scene */
    [[nodiscard]] FAssetId GetChosen();

    /** Chooses the scene Scene in Open Scene */
    void Choose(FAssetId Scene);

    /** Opens the chosen scene */
    void OpenChosen();

private: // Functions
    /** The documents that the waiting action closes */
    [[nodiscard]] TArray<class MEditorDocument*> GetClosing();

    /** Runs file.saveAll, with --force when bForce, then does what waited, or asks which changes to keep */
    void RunSaveAll(bool bForce);

    /** Finds the documents that both this editor and another program changed */
    [[nodiscard]] bool FindConflicts();

    /** Adds a line to List: Document and the first of Names */
    static void AddNames(FString& List, FStringView Document, const TArray<FString>& Names);

    /** How many objects of Documents are not saved */
    [[nodiscard]] static int32 CountUnsaved(const TArray<class MEditorDocument*>& Documents);

    /** Asks before the waiting action when the scene has unsaved changes, or runs it now */
    TResult<void> AskOrRun();

    /** Runs the waiting action now, throwing unsaved changes away */
    TResult<void> RunPending();

private: // Variables
    /** The editor */
    class MEditor& Editor;

    /** The dialogs' state, written by their library */
    FSceneDialogsData Data;

    /** Draws the dialogs */
    WSceneDialogsWidget Dialogs;
};
