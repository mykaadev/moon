#pragma once

#include "Core/CoreMinimal.h"

// The input's developer tools, such as the Input Monitor; Shipping builds leave them out
class LInputDeveloperLibrary final
{
public: // Functions
    LInputDeveloperLibrary() = delete;

#if ENGINE_BUILD_SHIPPING
    /** Adds nothing: Shipping builds have no developer tools */
    static void Register(class MRegistries&) {}
#else
    /** Registers the Input Monitor's tool in Registries */
    static void Register(class MRegistries& Registries);
#endif
};
