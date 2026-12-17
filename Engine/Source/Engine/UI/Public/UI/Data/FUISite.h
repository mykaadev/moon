#pragma once

#include "CoreMinimal.h"

// The line of code that drew a widget or registered a panel. A widget takes it as its last
// parameter with FUISite::Here() as the default, so each call records the caller's line
//
//     static bool Button(FStringView Label, FUISite Site = FUISite::Here());
struct FUISite final
{
    /** The source file, as the compiler named it */
    const char* File = "";

    /** The line in File */
    int32 Line = 0;

    /** The site of the call that uses this as a default argument or a default member value; empty in Shipping, which keeps no source paths */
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
