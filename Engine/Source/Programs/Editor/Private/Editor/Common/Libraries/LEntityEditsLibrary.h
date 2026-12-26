#pragma once

#include "Core/CoreMinimal.h"
#include "Editor/Common/Types/FEntityEdit.h"

// How a panel with property fields edits entities: one undo step from the first change to the last
class LEntityEditsLibrary final
{
public: // Functions
    LEntityEditsLibrary() = delete;

    /** Records Change of Entity and Others before it is made; opens the undo step, or in play only an edit */
    static void Record(TOptional<FEntityEdit>& Edit, class MEditor& Editor, FEntity Entity, const TArray<FEntity>& Others, FStringView Title,
        FEntityChange Change);

    /** Takes the edit back, for every entity it changed, and leaves no undo step */
    static void Cancel(TOptional<FEntityEdit>& Edit, class MEditor& Editor);

    /** Closes the edit's undo step, with the commands that make the same change; in play notes the values for after Stop */
    static void End(TOptional<FEntityEdit>& Edit, class MEditor& Editor);

    /** Ends the edit once no field is held, or at once in play; Esc takes an undo step back */
    static void EndFrame(TOptional<FEntityEdit>& Edit, class MEditor& Editor, bool bFieldHeld);

    /** Switches Entity on or off: at once in play, through an undoable command in edit */
    static void SetActive(class MEditor& Editor, FEntity Entity, bool bActive);

private:
    /** Starts an edit of Entity and Others; outside play it opens an undo step */
    [[nodiscard]] static FEntityEdit Begin(class MEditor& Editor, FEntity Entity, const TArray<FEntity>& Others, FStringView Title);

    /** Notes each value that Ended set in the playing world, which Stop offers to keep */
    static void NotePlay(class MEditor& Editor, const FEntityEdit& Ended);

    /** The commands that redo the changes of Ended on every entity it edited */
    [[nodiscard]] static TArray<FString> GetChangeCommands(class MEditor& Editor, const FEntityEdit& Ended);
};
