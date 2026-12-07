#pragma once

#include "Common/Data/FMenuItem.h"
#include "Common/Library/FMenus.h"
#include "CoreMinimal.h"

// Draws a menu's items, as a tool's library built them, inside an open menu or popup. It only
// draws, and reports what was chosen or typed; the tool's library runs it
class SMenuList final
{
public: // Functions
    SMenuList() = delete;

    /** Draws Items; the item chosen in this frame, or the field typed in, or nothing */
    [[nodiscard]] static FMenuChoice Draw(TArrayView<const FMenuItem> Items);

    /** Draws Items, hands the item chosen in this frame to Run, and shows what Run answers as a notice */
    static void DrawAndRun(TArrayView<const FMenuItem> Items, const TFunction<FMenus::FRunResult(const FMenuItem&, const FMenuChoice&)>& Run);
};
