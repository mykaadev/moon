#pragma once

#include "CoreMinimal.h"
#include "SetEditor/Data/FSetEditorData.h"

// The character as the game shows it, with a ring that turns it, the boxes of the sequence and the buttons that play it
class SSetPreview final
{
public: // Functions
    SSetPreview() = delete;

    /** Draws the buttons and the picture, Size points large */
    static void Draw(FSetEditorData& Data, class MEditorContext& Editor, FVector2 Size);

private: // Types
    /** Where the character stands, in points */
    struct FPlace final
    {
        /** The place of its entity */
        FVector2 Origin;

        /** How many points a centimeter takes */
        float Scale = 1.0f;
    };

private: // Functions
    /** Draws the character and what lies over it in the rest of the region */
    static void DrawPicture(FSetEditorData& Data, MEditorContext& Editor);

    /** Draws the buttons above the picture */
    static void DrawBar(FSetEditorData& Data, MEditorContext& Editor);

    /** A place and a size that keep every picture and box of the sequence in sight, so nothing jumps while it plays */
    [[nodiscard]] static FPlace FindPlace(const FSetEditorData& Data, MEditorContext& Editor, const FAnimationSequence& Sequence, FVector2 Size);

    /** Draws the layers over each other */
    static void DrawLayers(const class SUICanvas& Canvas, const FSetEditorData& Data, MEditorContext& Editor, const FPlace& Place);

    /** Draws the boxes of the sequence, and moves the chosen one with the mouse; true while the mouse is on it */
    static bool DrawBoxes(const SUICanvas& Canvas, FSetEditorData& Data, const FAnimationSequence& Sequence, const FPlace& Place, bool bMirror);

    /** Draws the ring of directions, and turns the character to the one that is pressed; true while the mouse is on it */
    static bool DrawRing(const SUICanvas& Canvas, FSetEditorData& Data, const FAnimationSequence& Sequence);
};
