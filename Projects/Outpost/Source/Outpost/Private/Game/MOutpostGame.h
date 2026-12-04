#pragma once

#include "Application/MGame.h"
#include "CoreMinimal.h"

// Outpost: a lunar outpost at dawn, the 3D showcase of the engine
class MOutpostGame final : public MGame
{
public: // Functions
    /** Registers the game's components with Types */
    static void RegisterComponents(class MComponentRegistry& Types);

    //~ Begin MApplicationClient
    void OnStart(class MApplication& Application) override;
    //~ End MApplicationClient
};
