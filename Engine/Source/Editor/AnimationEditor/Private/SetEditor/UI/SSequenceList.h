#pragma once

#include "CoreMinimal.h"
#include "SetEditor/Data/FSetEditorData.h"

// The sequences of a set by category, with a button that adds one. Flipbooks dropped here become sequences
class SSequenceList final
{
public: // Functions
    SSequenceList() = delete;

    /** Draws the list, Size points large */
    static void Draw(FSetEditorData& Data, class MEditorContext& Editor, FVector2 Size);

private: // Functions
    /** Draws the free rest of the list, which takes drops and has the menu too */
    static void DrawRest(FSetEditorData& Data, MEditorContext& Editor);

    /** Draws the line Row, and chooses or folds it when it is clicked */
    static void DrawRow(FSetEditorData& Data, const FSetRow& Row);
};
