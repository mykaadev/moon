#pragma once

#include "Application/Types/ApplicationTypes.h"
#include "Core/CoreMinimal.h"

// The mouse clicks of an automated run, for menus, tooltips and drags no one watches
class LScriptedClicksLibrary final
{
public: // Functions
    LScriptedClicksLibrary() = delete;

    /** The clicks in Text: frame:x,y, or frame:x,y, then right, move, down or up, separated by ';' */
    [[nodiscard]] static TResult<TArray<FScriptedClick>> Parse(FStringView Text);

    /** Queues in Window the mouse moves and button presses that Clicks make in the frame FrameCount, before the frame reads its events */
    static void Apply(TArrayView<const FScriptedClick> Clicks, uint64 FrameCount, class MWindow& Window);

private:
    /** Parses a click's last word: nothing for left, right, move, down or up; unset for any other */
    [[nodiscard]] static TOptional<EScriptedClickType> ParseType(FStringView Text);
};
