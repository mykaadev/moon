#pragma once

#include "CoreMinimal.h"
#include "SceneDialogs/Data/FSceneDialogsData.h"

// The scene dialogs' logic: new, open and quit, each after asking when the open scene has
// unsaved changes; saving, or saving under a new name; and what the dialogs show
class FSceneDialogs final
{
public: // Functions
    FSceneDialogs() = delete;

    /** The id of the "Save changes before closing?" dialog */
    static constexpr FStringView SavePromptId = "Scene.SavePrompt";

    /** The id of the Save Scene as dialog */
    static constexpr FStringView SaveAsDialogId = "Scene.SaveAs";

    /** The id of the Open Scene dialog */
    static constexpr FStringView OpenDialogId = "Scene.Open";

    /** The id of the "Changed on disk" dialog */
    static constexpr FStringView ConflictPromptId = "Scene.ConflictPrompt";

    /** Starts a new scene, after asking when the open scene has unsaved changes */
    static void New(class MEditor& Editor);

    /** Opens the scene Reference, such as "Scenes/Arena", after asking when the open scene has unsaved changes */
    static void Open(class MEditor& Editor, FStringView Reference);

    /** Quits the editor, after asking when the open scene has unsaved changes */
    static void Quit(class MEditor& Editor);

    /** Closes the prefab tab Index, after asking when it has unsaved changes */
    static void CloseTab(class MEditor& Editor, int32 Index);

    /** Shows the Open Scene dialog, with the first scene chosen */
    static void ShowOpen(class MEditor& Editor);

    /** Saves the scene, or asks for a name when it has no file yet, or which changes to keep when another program
     *  changed its files; then does what waited for it */
    static void SaveAll(class MEditor& Editor);

    /** Saves this editor's changes over the ones that other programs made, then does what waited for it */
    static void SaveOver(class MEditor& Editor);

    /** Opens the documents that other programs changed again, without the changes made here, saves the others, then
     *  does what waited */
    static void TakeFromDisk(class MEditor& Editor);

    /** The documents and objects that both this editor and another program changed, as SaveAll found them */
    [[nodiscard]] static const FUnsavedSummary& GetConflicts(class MEditor& Editor);

    /** Shows the Save Scene as dialog, with a name to start from */
    static void ShowSaveAs(class MEditor& Editor);

    /** The dialog to open in this frame, once, or empty */
    [[nodiscard]] static FString TakeDialogToOpen(class MEditor& Editor);

    /** What the waiting action would lose: the unsaved objects of each document that it closes */
    [[nodiscard]] static FUnsavedSummary DescribeUnsaved(class MEditor& Editor);

    /** Throws the unsaved changes away and does what waited */
    static void Discard(class MEditor& Editor);

    /** Forgets what waited, as Cancel does */
    static void Cancel(class MEditor& Editor);

    /** The name typed in Save Scene as */
    [[nodiscard]] static const FString& GetName(class MEditor& Editor);

    /** Keeps the name typed in Save Scene as */
    static void SetName(class MEditor& Editor, FStringView Name);

    /** Whether the typed name can be used, and what the line under the field says */
    [[nodiscard]] static FSceneNameCheck CheckName(class MEditor& Editor);

    /** Saves the scene under the typed name, then does what waited for it */
    static void ConfirmSaveAs(class MEditor& Editor);

    /** The project's scenes, sorted by path, with the active document's marked open */
    [[nodiscard]] static TArray<FSceneChoice> GetScenes(class MEditor& Editor);

    /** The scene chosen in Open Scene */
    [[nodiscard]] static FAssetId GetChosen(class MEditor& Editor);

    /** Chooses the scene Scene in Open Scene */
    static void Choose(class MEditor& Editor, FAssetId Scene);

    /** Opens the chosen scene */
    static void OpenChosen(class MEditor& Editor);

private:
    /** The documents that the waiting action closes: all of them for Quit, the tab for CloseTab, else the scene */
    [[nodiscard]] static TArray<class MEditorDocument*> GetClosing(class MEditor& Editor);

    /** Runs file.saveAll, with --force when bForce, then does what waited for it, which a failed save stops */
    static void RunSaveAll(class MEditor& Editor, bool bForce);

    /** Finds the documents that both this editor and another program changed; false when there are none */
    [[nodiscard]] static bool FindConflicts(class MEditor& Editor);

    /** Adds a line to List: Document and the first of Names */
    static void AddNames(FString& List, FStringView Document, const TArray<FString>& Names);

    /** Asks before the waiting action when the scene has unsaved changes, or runs it now */
    static void AskOrRun(class MEditor& Editor);

    /** Runs the waiting action now, throwing unsaved changes away */
    static void RunPending(class MEditor& Editor);

    /** The dialogs' state, held by their tool */
    [[nodiscard]] static struct FSceneDialogsData& GetData(const class MEditor& Editor);
};
