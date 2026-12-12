#pragma once

#include "CoreMinimal.h"
#include "DeveloperTools/Data/FDeveloperToolsData.h"

#if !ENGINE_BUILD_SHIPPING

// The developer overlay's work: showing and hiding it, and running the keys of commands
class FDeveloperTools final
{
public: // Functions
    FDeveloperTools() = delete;

    /** Shows or hides the overlay's panels when its key was pressed this frame, and runs the command whose keys were pressed */
    static void Update(FDeveloperToolsData& Data, class MApplication& Application);

    /** True while the overlay's menu bar shows */
    [[nodiscard]] static bool IsMenuBarShown(const FDeveloperToolsData& Data, class MApplication& Application);
};

#endif
