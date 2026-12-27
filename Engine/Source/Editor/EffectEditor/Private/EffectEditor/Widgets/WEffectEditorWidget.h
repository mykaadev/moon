#pragma once

#include "EffectEditor/Types/FEffectEditorData.h"

// The preview of an effect over the timeline of its emitters
class WEffectEditorWidget final
{
public: // Functions
    WEffectEditorWidget() = delete;

    /** Draws the window, Size pixels big */
    static void Draw(FEffectEditorData& Data, class IEditorContext& Editor, FVector2 Size);

private:
    /** Draws the buttons over the preview */
    static void DrawBar(FEffectEditorData& Data, IEditorContext& Editor);

    /** Draws the bar of each emitter, and the button that adds one */
    static void DrawTimeline(FEffectEditorData& Data, IEditorContext& Editor, FVector2 Size);

    /** What the timeline shows */
    [[nodiscard]] static FTimelineView MakeTimeline(const FEffectEditorData& Data);

    /** Moves the emitter that a person drags in the timeline */
    static void MoveEmitter(FEffectEditorData& Data, const FTimelineChange& Change);

    /** Handles the keys of the window */
    static void HandleKeys(FEffectEditorData& Data, IEditorContext& Editor);
};
