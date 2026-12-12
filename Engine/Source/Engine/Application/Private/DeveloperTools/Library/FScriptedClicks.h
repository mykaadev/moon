#pragma once

#include "Application/ApplicationTypes.h"
#include "CoreMinimal.h"

// The mouse clicks of an automated run, which open menus, show tooltips and drag in a run that no
// one watches
//
//     TResult<TArray<FScriptedClick>> Clicks = FScriptedClicks::Parse("40:1200,300,right;50:600,400,move");
//     FScriptedClicks::Apply(Clicks.GetValue(), FrameCount, UI);
class FScriptedClicks final
{
public: // Functions
    FScriptedClicks() = delete;

    /** The clicks in Text: frame:x,y, or frame:x,y, then right, move, down or up, separated by ';' */
    [[nodiscard]] static TResult<TArray<FScriptedClick>> Parse(FStringView Text);

    /** Gives UI the mouse moves and button presses that Clicks make in the frame FrameCount */
    static void Apply(TArrayView<const FScriptedClick> Clicks, uint64 FrameCount, class MUIContext& UI);

private:
    /** The type a click's last word names: nothing for a left click, right, move, down or up; unset for any other word */
    [[nodiscard]] static TOptional<EScriptedClickType> ParseType(FStringView Text);
};
