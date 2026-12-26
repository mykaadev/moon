#pragma once

#include "Core/CoreMinimal.h"

// Draws the flipbook editor: the playing picture over the timeline of its frames
class WFlipbookEditorWidget final
{
public: // Functions
    /** Draws InData for InEditor */
    WFlipbookEditorWidget(class MEditor& InEditor, struct FFlipbookEditorData& InData);

    /** Draws the picture and the timeline, Size pixels big */
    void Draw(FVector2 Size);

private:
    /** Draws the buttons that play and step, the speeds and what shows */
    void DrawBar();

    /** Draws the frame that is due, with the one before behind it */
    void DrawPicture();

    /** Draws the frame at Index with its pivot at Pivot; Tint colors it */
    void DrawFrame(const class WUICanvasWidget& Canvas, int32 Index, FVector2 Pivot, float Scale, FColor Tint) const;

    /** Draws the buttons that change the frames, then the frames in a row */
    void DrawTimeline(FVector2 Size);

    /** Draws the frames as wide as they are long, their events and the playhead */
    void DrawFrames();

    /** Draws the menu that adds frames, and runs the keys */
    void RunActions();

private: // Variables
    /** The editor */
    class MEditor& Editor;

    /** What to draw */
    struct FFlipbookEditorData& Data;
};
