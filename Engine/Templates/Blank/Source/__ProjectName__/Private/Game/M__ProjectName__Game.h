#pragma once

#include "Application/MApplication.h"
#include "Application/MGame.h"
#include "CoreMinimal.h"
#include "Input/MInput.h"
#include "Rendering/MRenderer.h"

// The game: opens a window and quits on Escape
class M{{ProjectName}}Game final : public MGame
{
public: // Functions
    //~ Begin MApplicationClient
    void OnStart(MApplication& Application) override;

    void OnUpdate(MApplication& Application, float /*DeltaTime*/) override;
    //~ End MApplicationClient

private: // Variables
    /** Color of the empty screen */
    static constexpr FColor BackgroundColor{30, 34, 42};
};
