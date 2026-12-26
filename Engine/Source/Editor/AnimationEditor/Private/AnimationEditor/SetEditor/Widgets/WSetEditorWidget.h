#pragma once

#include "AnimationEditor/SetEditor/Types/FSetEditorData.h"
#include "Core/CoreMinimal.h"

// The window of an animation set: its sequences beside the preview, the pictures and the timeline of the chosen one
class WSetEditorWidget final
{
public: // Functions
    WSetEditorWidget() = delete;

    /** Draws the window, Size points large */
    static void Draw(FSetEditorData& Data, class IEditorContext& Editor, FVector2 Size);

private: // Functions
    /** Draws the timeline with the notifies of the sequence, and its button and menu */
    static void DrawTimeline(FSetEditorData& Data, IEditorContext& Editor, FVector2 Size);

    /** The timeline of the chosen sequence */
    [[nodiscard]] static FTimelineView MakeTimeline(const FSetEditorData& Data, IEditorContext& Editor, const FAnimationSequence& Sequence);

    /** Handles the keys while the window has them */
    static void HandleKeys(FSetEditorData& Data, IEditorContext& Editor);
};
