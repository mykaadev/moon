#pragma once

#include "CoreMinimal.h"

// The application's tools for developers: the Stats and Output Log panels. Shipping builds leave
// them out, and there Register adds nothing
class FApplicationDeveloper final
{
public: // Functions
    FApplicationDeveloper() = delete;

#if ENGINE_BUILD_SHIPPING
    /** Adds nothing: Shipping builds have no developer tools */
    static void Register(class MRegistries&) {}
#else
    /** Registers the tools in Registries */
    static void Register(class MRegistries& Registries);

    /** The panels a tool of Session adds its panel to; null when the session has no application that shows developer tools */
    [[nodiscard]] static class MUIPanelRegistry* FindPanels(class MSession& Session);
#endif
};
