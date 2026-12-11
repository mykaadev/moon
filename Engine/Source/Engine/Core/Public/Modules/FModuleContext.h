#pragma once

#include "CoreMinimal.h"

// What a module's Startup gets: the program-wide objects a module adds its settings and debug
// categories to. The application owns each of them, and they outlive every module
//
//     void Startup(const FModuleContext& Context) override
//     {
//         MScatter::RegisterSettings(Context.Settings);
//     }
struct FModuleContext final
{
    /** The settings, owned by the application */
    class MSettings& Settings;

    /** The debug drawing, owned by the application's session; null in Shipping builds */
    class MDebugDraw* Debug = nullptr;
};
