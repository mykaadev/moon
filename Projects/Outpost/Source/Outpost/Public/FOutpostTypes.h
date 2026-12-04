#pragma once

#include "CoreMinimal.h"

// Registers Outpost's components and behaviors, so tools show, edit and save them
class FOutpostTypes final
{
public: // Functions
    FOutpostTypes() = delete;

    /** Registers the game's types with Types */
    static void Register(class MComponentRegistry& Types);
};
