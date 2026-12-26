#pragma once

#include "Core/CoreMinimal.h"
#include "Editor/SceneDialogs/Types/FSceneDialogsData.h"

// The scene dialogs' logic: new, open, quit, save and save as
class LSceneDialogsLibrary final
{
public: // Functions
    LSceneDialogsLibrary() = delete;

    /** The id of the "Save changes before closing?" dialog */
    static constexpr FStringView SavePromptId = "Scene.SavePrompt";

    /** The id of the Save Scene As dialog */
    static constexpr FStringView SaveAsDialogId = "Scene.SaveAs";

    /** The id of the Open Scene dialog */
    static constexpr FStringView OpenDialogId = "Scene.Open";

    /** The id of the "Changed on disk" dialog */
    static constexpr FStringView ConflictPromptId = "Scene.ConflictPrompt";

    /** Starts a new scene, after asking when the open scene has unsaved changes, or an error when it needs an answer and nobody is there */
    static TResult<void> New(class MEditor& Editor);

    /** Opens the scene Reference, after asking when the open scene has unsaved changes, or an error when it needs an answer and nobody is there */
    static TResult<void> Open(class MEditor& Editor, FStringView Reference);

    /** Quits the editor, after asking when the open scene has unsaved changes, or an error when it needs an answer and nobody is there */
    static TResult<void> Quit(class MEditor& Editor);

    /** Closes the prefab tab Index, after asking when it has unsaved changes, or an error when it needs an answer and nobody is there */
    static TResult<void> CloseTab(class MEditor& Editor, int32 Index);

    /** Shows the Open Scene dialog, with the first scene chosen */
    static void ShowOpen(class MEditor& Editor);

    /** Saves the scene, or asks for a name or which changes to keep; then does what waited for it */
    static void SaveAll(class MEditor& Editor);

    /** Saves this editor's changes over the ones that other programs made */
    static void SaveOver(class MEditor& Editor);

    /** Reopens documents other programs changed, saves the others, then does what waited */
    static void TakeFromDisk(class MEditor& Editor);

    /** The documents and objects that both this editor and another program changed */
    [[nodiscard]] static const FUnsavedSummary& GetConflicts(class MEditor& Editor);

    /** Shows the Save Scene As dialog, with a name to start from */
    static void ShowSaveAs(class MEditor& Editor);

    /** The dialog to open in this frame, once, or empty */
    [[nodiscard]] static FString TakeDialogToOpen(class MEditor& Editor);

    /** What the waiting action would lose: the unsaved objects of each document that it closes */
    [[nodiscard]] static FUnsavedSummary DescribeUnsaved(class MEditor& Editor);

    /** Throws the unsaved changes away and does what waited */
    static void Discard(class MEditor& Editor);

    /** Forgets what waited, as Cancel does */
    static void Cancel(class MEditor& Editor);

    /** The name typed in Save Scene As */
    [[nodiscard]] static const FString& GetName(class MEditor& Editor);

    /** Keeps the name typed in Save Scene As */
    static void SetName(class MEditor& Editor, FStringView Name);

    /** Whether the typed name can be used, and what the line under the field says */
    [[nodiscard]] static FSceneNameCheck CheckName(class MEditor& Editor);

    /** Saves the scene under the typed name, and the rest when Save All asked; then does what waited */
    static void ConfirmSaveAs(class MEditor& Editor);

    /** The project's scenes, sorted by path, with the open one marked, also while a prefab is in front */
    [[nodiscard]] static TArray<FSceneChoice> GetScenes(class MEditor& Editor);

    /** The scene chosen in Open Scene */
    [[nodiscard]] static FAssetId GetChosen(class MEditor& Editor);

    /** Chooses the scene Scene in Open Scene */
    static void Choose(class MEditor& Editor, FAssetId Scene);

    /** Opens the chosen scene */
    static void OpenChosen(class MEditor& Editor);

private:
    /** The documents that the waiting action closes */
    [[nodiscard]] static TArray<class MEditorDocument*> GetClosing(class MEditor& Editor);

    /** Runs file.saveAll, with --force when bForce, then does what waited, or asks which changes to keep */
    static void RunSaveAll(class MEditor& Editor, bool bForce);

    /** Finds the documents that both this editor and another program changed */
    [[nodiscard]] static bool FindConflicts(class MEditor& Editor);

    /** Adds a line to List: Document and the first of Names */
    static void AddNames(FString& List, FStringView Document, const TArray<FString>& Names);

    /** How many objects of Documents are not saved */
    [[nodiscard]] static int32 CountUnsaved(const TArray<class MEditorDocument*>& Documents);

    /** Asks before the waiting action when the scene has unsaved changes, or runs it now */
    static TResult<void> AskOrRun(class MEditor& Editor);

    /** Runs the waiting action now, throwing unsaved changes away */
    static TResult<void> RunPending(class MEditor& Editor);

    /** The dialogs' state, held by their tool */
    [[nodiscard]] static struct FSceneDialogsData& GetData(const class MEditor& Editor);
};
