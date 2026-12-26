#pragma once

#include "Core/CoreMinimal.h"

// The application's developer tools; Shipping builds leave them out
class LApplicationDeveloperLibrary final
{
public: // Functions
    LApplicationDeveloperLibrary() = delete;

#if ENGINE_BUILD_SHIPPING
    /** Adds nothing: Shipping builds have no developer tools */
    static void Register(class MRegistries&) {}
#else
    /** Registers the tools in Registries */
    static void Register(class MRegistries& Registries);
#endif
};
