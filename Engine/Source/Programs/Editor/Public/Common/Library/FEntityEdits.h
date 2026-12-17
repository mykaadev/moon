#pragma once

#include "Common/Data/FEntityEdit.h"
#include "CoreMinimal.h"

// How a panel with property fields edits entities: one undo step from the first change to the last
class FEntityEdits final
{
public: // Functions
    FEntityEdits() = delete;

    /** Records Change of Entity and Others before it is made; opens the undo step, not in play */
    static void Record(TOptional<FEntityEdit>& Edit, class MEditor& Editor, MEntity Entity, const TArray<MEntity>& Others, FStringView Title,
        FEntityChange Change);

    /** Takes the edit back, for every entity it changed, and leaves no undo step */
    static void Cancel(TOptional<FEntityEdit>& Edit, class MEditor& Editor);

    /** Closes the edit's undo step, with the commands that make the same change */
    static void End(TOptional<FEntityEdit>& Edit, class MEditor& Editor);

    /** Ends the edit once no field is held; Esc takes it back */
    static void EndFrame(TOptional<FEntityEdit>& Edit, class MEditor& Editor, bool bFieldHeld);

    /** Switches Entity on or off: at once in play, through an undoable command in edit */
    static void SetActive(class MEditor& Editor, MEntity Entity, bool bActive);

private:
    /** Opens an undo step for Entity and Others */
    [[nodiscard]] static FEntityEdit Begin(class MEditor& Editor, MEntity Entity, const TArray<MEntity>& Others, FStringView Title);

    /** The commands that redo the changes of Ended on every entity it edited */
    [[nodiscard]] static TArray<FString> GetChangeCommands(class MEditor& Editor, const FEntityEdit& Ended);
};
