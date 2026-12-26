#pragma once

#include "Application/DeveloperTools/Types/FDeveloperToolsData.h"
#include "Core/CoreMinimal.h"

#if !ENGINE_BUILD_SHIPPING

// The developer overlay's work: showing and hiding it, and running the keys of commands
class LDeveloperToolsLibrary final
{
public: // Functions
    LDeveloperToolsLibrary() = delete;

    /** Shows or hides the overlay's panels on its key, and runs key commands */
    static void Update(FDeveloperToolsData& Data, class MApplication& Application);

    /** True while the overlay's menu bar shows */
    [[nodiscard]] static bool IsMenuBarShown(const FDeveloperToolsData& Data, class MApplication& Application);
};

#endif
