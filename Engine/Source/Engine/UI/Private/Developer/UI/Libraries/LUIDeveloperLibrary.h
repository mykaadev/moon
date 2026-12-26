#pragma once

#include "Core/CoreMinimal.h"

// The UI inspector's panel, commands and setting for developers
class LUIDeveloperLibrary final
{
public: // Variables
    /** The command that opens or closes the UI inspector */
    static constexpr FStringView InspectCommand = FStringView("ui.inspect");

public: // Functions
    LUIDeveloperLibrary() = delete;

#if ENGINE_BUILD_SHIPPING
    /** Adds nothing: Shipping builds have no developer tools */
    static void Register(class MRegistries&) {}
#else
    /** Registers the UI inspector's panel, commands and setting in Registries */
    static void Register(class MRegistries& Registries);
#endif
};
