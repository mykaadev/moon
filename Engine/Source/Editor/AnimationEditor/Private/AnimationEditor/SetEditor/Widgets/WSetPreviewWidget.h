#pragma once

#include "AnimationEditor/Pictures/Widgets/WCharacterWidget.h"
#include "AnimationEditor/SetEditor/Types/FSetEditorData.h"
#include "Core/CoreMinimal.h"

// The character as the game shows it, with a ring that turns it, the boxes of the sequence and the buttons that play it
class WSetPreviewWidget final
{
public: // Functions
    WSetPreviewWidget() = delete;

    /** Draws the buttons and the picture, Size points large */
    static void Draw(FSetEditorData& Data, class IEditorContext& Editor, FVector2 Size);

private: // Functions
    /** Draws the character and what lies over it in the rest of the region */
    static void DrawPicture(FSetEditorData& Data, IEditorContext& Editor);

    /** Draws the model of the set and what lies over it in the rest of the region */
    static void DrawModel(FSetEditorData& Data, IEditorContext& Editor);

    /** Writes where the sequence is and what is wrong with it, Rest points short of the right side */
    static void DrawWords(const class WUICanvasWidget& Canvas, const FSetEditorData& Data, IEditorContext& Editor, const FAnimationSequence& Sequence, float Rest);

    /** Draws the buttons above the picture */
    static void DrawBar(FSetEditorData& Data, IEditorContext& Editor);

    /** A place and a size that keep every picture and box of the sequence in sight, so nothing jumps while it plays */
    [[nodiscard]] static FCharacterPlace FindPlace(const FSetEditorData& Data, IEditorContext& Editor, const FAnimationSequence& Sequence, FVector2 Size);

    /** Draws the boxes of the sequence, and moves the chosen one with the mouse; true while the mouse is on it */
    static bool DrawBoxes(const WUICanvasWidget& Canvas, FSetEditorData& Data, const FAnimationSequence& Sequence, const FCharacterPlace& Place, bool bMirror);

    /** Draws the ring of directions, and turns the character to the one that is pressed; true while the mouse is on it */
    static bool DrawRing(const WUICanvasWidget& Canvas, FSetEditorData& Data, const FAnimationSequence& Sequence);
};
