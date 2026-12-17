#pragma once

#include "CoreMinimal.h"
#include "Input/InputTypes.h"

#if !ENGINE_BUILD_SHIPPING

// The developer overlay's state: its toggle key. Only the FDeveloperTools library writes it
struct FDeveloperToolsData final
{
    /** The key that shows and hides the overlay, when it has one */
    TOptional<EKey> ToggleKey;
};

#endif
