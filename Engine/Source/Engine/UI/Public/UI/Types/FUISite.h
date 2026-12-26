#pragma once

#include "Core/CoreMinimal.h"

// The code line that drew a widget or registered a panel
struct FUISite final
{
    /** The source file, as the compiler named it */
    const char* File = "";

    /** The line in File */
    int32 Line = 0;

    /** The site of the call using this as a default argument or member value; empty in Shipping */
#if ENGINE_BUILD_SHIPPING
    [[nodiscard]] static consteval FUISite Here()
    {
        return FUISite();
    }
#else
    [[nodiscard]] static consteval FUISite Here(const char* File = __builtin_FILE(), int32 Line = __builtin_LINE())
    {
        FUISite Site;
        Site.File = File;
        Site.Line = Line;
        return Site;
    }
#endif
};
