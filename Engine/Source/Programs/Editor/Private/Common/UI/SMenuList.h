#pragma once

#include "Common/Data/FMenuItem.h"
#include "CoreMinimal.h"

// Draws a menu's items inside an open menu or popup, and reports what was chosen or typed
class SMenuList final
{
public: // Functions
    SMenuList() = delete;

    /** Draws Items; the item chosen in this frame, or the field typed in, or nothing */
    [[nodiscard]] static FMenuChoice Draw(TArrayView<const FMenuItem> Items);

private:
    /** Draws a command, lines or action item in its tone, with its tooltip; true when chosen */
    [[nodiscard]] static bool DrawChoosable(const FMenuItem& Item);

    /** Draws a field item, the Index-th of its menu; the text when typed in this frame */
    [[nodiscard]] static TOptional<FString> DrawField(const FMenuItem& Item, int32 Index);
};
