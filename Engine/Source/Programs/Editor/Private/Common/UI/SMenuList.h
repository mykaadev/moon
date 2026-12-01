#pragma once

#include "Common/Data/FMenuItem.h"
#include "CoreMinimal.h"

// Draws a menu's items, as a tool's library built them, inside an open menu or popup. It only
// draws, and reports what was chosen or typed; the tool's library runs it
class SMenuList final
{
public: // Functions
    SMenuList() = delete;

    /** Draws Items; the item chosen in this frame, or the field typed in, or nothing */
    [[nodiscard]] static FMenuChoice Draw(TArrayView<const FMenuItem> Items);
};
