#pragma once

#include "Core/CoreMinimal.h"

// A font of the UI layer's font atlas, drawn at any size; empty when there is none
struct FUIFont final
{
    /** True when it names a font */
    [[nodiscard]] bool IsValid() const { return Font != nullptr; }

    /** The atlas's font */
    struct ImFont* Font = nullptr;
};
