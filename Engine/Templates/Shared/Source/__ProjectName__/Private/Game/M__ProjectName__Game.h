#pragma once

#include "Application/MApplication.h"
#include "Application/MGame.h"
#include "CoreMinimal.h"

// The game: opens a window and quits on Escape
class M{{ProjectName}}Game final : public MGame
{
public: // Functions
    //~ Begin MApplicationClient
    void OnStart(MApplication& Application) override;

    void OnUpdate(MApplication& Application, float /*DeltaTime*/) override;
    //~ End MApplicationClient
};
