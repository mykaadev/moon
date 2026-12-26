#pragma once

#include "AnimationEditor/SetEditor/Types/FSetEditorData.h"
#include "Core/CoreMinimal.h"

// The sequences of a set by category, with a button that adds one. Flipbooks dropped here become sequences
class WSequenceListWidget final
{
public: // Functions
    WSequenceListWidget() = delete;

    /** Draws the list, Size points large */
    static void Draw(FSetEditorData& Data, class IEditorContext& Editor, FVector2 Size);

private: // Functions
    /** Draws the free rest of the list, which takes drops and has the menu too */
    static void DrawRest(FSetEditorData& Data, IEditorContext& Editor);

    /** Draws the line Row, and chooses or folds it when it is clicked */
    static void DrawRow(FSetEditorData& Data, const FSetRow& Row);
};
