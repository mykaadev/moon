#pragma once

#include "Application/Data/FGameDrawOptions.h"
#include "CoreMinimal.h"
#include "Rendering/Data/FRenderFrame.h"
#include "Rendering/RenderingTypes.h"

// Draws a game's world as the game sees it
class FGameDrawing final
{
public: // Functions
    FGameDrawing() = delete;

    /** Draws World for Client with WorldRenderer; returns the frame drawn */
    static FRenderFrame Draw(class MApplicationClient& Client, class MWorld& World, const class MDebugDraw* Debug,
        const class MRenderViews& Views, class MRenderer& Renderer, class MWorldRenderer& WorldRenderer, const FGameDrawOptions& Options,
        TOptional<FFrozenCulling>& Frozen);
};
