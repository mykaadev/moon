#pragma once

#include "Core/CoreMinimal.h"

// Draws the panel beside an animation graph
class WAnimationGraphPaneWidget final
{
public: // Functions
    /** Draws InData for InEditor */
    WAnimationGraphPaneWidget(struct FAnimationGraphPaneData& InData, class IEditorContext& InEditor);

    /** Draws the panel, Size pixels big */
    void Draw(FVector2 Size);

private: // Functions
    /** Draws whose picture it is, and the buttons that hold and restart the preview */
    void DrawBar();

    /** Draws the character with its states and its sequence, Size pixels big */
    void DrawPicture(const struct CAnimationGraphStateComponent& State, const struct FAnimationSet* Set, FVector2 Size);

    /** Draws the values of the graph, each with a field to change it */
    void DrawValues(const CAnimationGraphStateComponent& State);

    /** Draws the field of the value at Place, and changes it */
    void DrawValue(const struct FNamedValue& Value, int32 Place);

    /** Draws the three numbers of Place */
    [[nodiscard]] static bool DrawPlace(struct FVector& Place);

    /** Draws a pad on which the mouse turns Way. For a model, up on the pad is ahead of it: its X is forward and its Y right */
    [[nodiscard]] bool DrawPad(FVector2& Way) const;

    /** Draws the slots under the values, each with a button to play a sequence over it */
    void DrawSlots(const CAnimationGraphStateComponent& State, const FAnimationSet& Set);

    /** Draws the arrows out of the states that it is in, each with what it waits for. A click takes one */
    void DrawWays(const CAnimationGraphStateComponent& State);

    /** Draws the sequences of Set, which can be dragged onto the graph */
    void DrawSequences(const FAnimationSet& Set);

    /** What the character shows, in the preview or in the game */
    [[nodiscard]] const struct CAnimatorStateComponent& FindShown() const;

    /** The names of the sequences that it shows, each once */
    [[nodiscard]] TArray<FString> FindPlaying() const;

private: // Variables
    /** What to draw */
    FAnimationGraphPaneData& Data;

    /** The editor */
    IEditorContext& Editor;
};
