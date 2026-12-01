#pragma once

#include "CoreMinimal.h"
#include "SceneDialogs/Data/SceneDialogsData.h"

// The scene dialogs' library: starting a new scene, opening one and quitting, each after asking
// when the open scene has unsaved changes; saving, or saving under a new name; and what the
// dialogs show. The state is the editor's FSceneDialogsData; every step ends in a scene command
//
// Owner of:   nothing; the state is the editor's FSceneDialogsData
// Writes:     that state; the scene through the scene commands; notifications of what they did
// Reads:      the editor's scene
// Events:     none
// Uses:       the editor, its commands
// Saved:      nothing
class FSceneDialogs final
{
public: // Functions
    FSceneDialogs() = delete;

    /** The ids of the dialogs */
    static constexpr FStringView SavePromptId = "Scene.SavePrompt";
    static constexpr FStringView SaveAsDialogId = "Scene.SaveAs";
    static constexpr FStringView OpenDialogId = "Scene.Open";

    /** Starts a new scene, opens the scene Reference, such as "Scenes/Arena", or quits; each asks first when the open scene has unsaved changes */
    static void New(class MEditor& Editor);
    static void Open(class MEditor& Editor, FStringView Reference);
    static void Quit(class MEditor& Editor);

    /** Shows the Open Scene dialog, with the first scene chosen */
    static void ShowOpen(class MEditor& Editor);

    /** Saves the scene, or asks for a name when it has no file yet; then does what waited for it */
    static void SaveAll(class MEditor& Editor);

    /** Shows the Save Scene as dialog, with a name to start from */
    static void ShowSaveAs(class MEditor& Editor);

    /** The dialog to open in this frame, once, or empty */
    [[nodiscard]] static FString TakeDialogToOpen(class MEditor& Editor);

    /** What would be lost if the scene closed now */
    [[nodiscard]] static FUnsavedSummary DescribeUnsaved(class MEditor& Editor);

    /** Throws the unsaved changes away and does what waited */
    static void Discard(class MEditor& Editor);

    /** Forgets what waited, as Cancel does */
    static void Cancel(class MEditor& Editor);

    /** The name typed in Save Scene as, and keeping what is typed */
    [[nodiscard]] static const FString& GetName(class MEditor& Editor);
    static void SetName(class MEditor& Editor, FStringView Name);

    /** Whether the typed name can be used, and what the line under the field says */
    [[nodiscard]] static FSceneNameCheck CheckName(class MEditor& Editor);

    /** Saves the scene under the typed name, then does what waited for it */
    static void ConfirmSaveAs(class MEditor& Editor);

    /** The project's scenes, the one chosen in Open Scene, and choosing one */
    [[nodiscard]] static TArray<FString> GetScenes(class MEditor& Editor);
    [[nodiscard]] static const FString& GetChosen(class MEditor& Editor);
    static void Choose(class MEditor& Editor, FStringView Reference);

    /** Opens the chosen scene */
    static void OpenChosen(class MEditor& Editor);
};
