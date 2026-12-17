#pragma once

#include "CoreMinimal.h"

// The UI's tools for developers: the UI inspector's panel, commands and setting. Shipping builds
// leave them out, and there Register adds nothing
class FUIDeveloper final
{
public: // Variables
    /** The command that opens or closes the UI inspector */
    static constexpr FStringView InspectCommand = FStringView("ui.inspect");

public: // Functions
    FUIDeveloper() = delete;

#if ENGINE_BUILD_SHIPPING
    /** Adds nothing: Shipping builds have no developer tools */
    static void Register(class MRegistries&) {}
#else
    /** Registers the UI inspector's panel, commands and setting in Registries */
    static void Register(class MRegistries& Registries);
#endif
};
