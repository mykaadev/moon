#pragma once

#include "Core/CoreMinimal.h"

// How the editor shows the entities with the engine's own components, told the same way as any module tells it for its own
class LBuiltInEntityKindsLibrary final
{
public: // Functions
    LBuiltInEntityKindsLibrary() = delete;

    /** Adds them to Kinds */
    static void Register(class MEntityKindRegistry& Kinds);
};
