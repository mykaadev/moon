#pragma once

#include "Core/CoreMinimal.h"
#include "Editor/FlipbookEditor/Types/FFlipbookEditorData.h"
#include "EditorFramework/Menus/Libraries/LMenusLibrary.h"

// The library of the flipbook editor: it plays a flipbook and changes its frames
class LFlipbookEditorLibrary final
{
public: // Functions
    LFlipbookEditorLibrary() = delete;

    /** Reads the .flipbook file again */
    static void Read(FFlipbookEditorData& Data, class MEditor& Editor);

    /** Writes the flipbook into its file for undo; the text to show, or why it failed */
    [[nodiscard]] static TResult<FString> Save(FFlipbookEditorData& Data, class MEditor& Editor);

    /** Goes on playing by the time since the last call */
    static void Update(FFlipbookEditorData& Data, class MEditor& Editor);

    /** The step that shows now */
    [[nodiscard]] static int32 GetStep(const FFlipbookEditorData& Data);

    /** Plays or holds; one that ended starts again */
    static void TogglePlay(FFlipbookEditorData& Data);

    /** Holds, and goes By steps on or back */
    static void StepBy(FFlipbookEditorData& Data, int32 By);

    /** Holds at Place, in steps from the first frame */
    static void GoTo(FFlipbookEditorData& Data, int32 Place);

    /** The chosen frame, or null */
    [[nodiscard]] static FFlipbookFrame* FindChosen(FFlipbookEditorData& Data);

    /** Moves the chosen frame By places */
    static void Move(FFlipbookEditorData& Data, int32 By);

    /** Adds a copy of the chosen frame after it */
    static void Duplicate(FFlipbookEditorData& Data);

    /** Deletes the chosen frame */
    static void Delete(FFlipbookEditorData& Data);

    /** The menu that adds frames: every piece of the texture at once, then each */
    [[nodiscard]] static TArray<FMenuItem> BuildAddMenu(const FFlipbookEditorData& Data, class MEditor& Editor);

    /** Adds the frames of Item after the chosen one; an item without a piece adds them all */
    static void AddFrames(FFlipbookEditorData& Data, class MEditor& Editor, const FMenuItem& Item);

    /** The piece of the frame at Index, or null when the texture has none with its name */
    [[nodiscard]] static const struct FSpritePiece* FindPiece(const FFlipbookEditorData& Data, class MEditor& Editor, int32 Index);

    /** What is wrong with the frames, in words; empty when nothing is */
    [[nodiscard]] static FString FindWarning(const FFlipbookEditorData& Data, class MEditor& Editor);

private:
    /** Goes to the chosen frame, unless it plays */
    static void ShowChosen(FFlipbookEditorData& Data);
};
