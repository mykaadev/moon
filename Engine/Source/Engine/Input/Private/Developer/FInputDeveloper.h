#pragma once

#include "CoreMinimal.h"

// The input's tools for developers: the Input Monitor. Shipping builds leave them out, and there
// Register adds nothing
class FInputDeveloper final
{
public: // Functions
    FInputDeveloper() = delete;

#if ENGINE_BUILD_SHIPPING
    /** Adds nothing: Shipping builds have no developer tools */
    static void Register(class MRegistries&) {}
#else
    /** Registers the Input Monitor's tool in Registries */
    static void Register(class MRegistries& Registries);
#endif
};
