#pragma once

#include "CoreMinimal.h"

// Calls a game class's RegisterComponents, for IMPLEMENT_GAME
class FGameComponents final
{
public: // Functions
    FGameComponents() = delete;

    /** Calls GameClass::RegisterComponents(Types) when GameClass has it */
    template <typename GameClass>
    static void Register(class MComponentRegistry& Types)
    {
        if constexpr (requires { GameClass::RegisterComponents(Types); })
        {
            GameClass::RegisterComponents(Types);
        }
    }
};
