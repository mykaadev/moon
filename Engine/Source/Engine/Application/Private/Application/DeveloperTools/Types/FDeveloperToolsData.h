#pragma once

#include "Core/CoreMinimal.h"
#include "Input/Types/InputTypes.h"

#if !ENGINE_BUILD_SHIPPING

// The developer overlay's state: its toggle key. Only the LDeveloperToolsLibrary library writes it
struct FDeveloperToolsData final
{
    /** The key that shows and hides the overlay, when it has one */
    TOptional<EKey> ToggleKey;
};

#endif
