#pragma once

#include "Application/Types/FGameDrawOptions.h"
#include "Core/CoreMinimal.h"
#include "Rendering/Types/FRenderFrame.h"
#include "Rendering/Types/RenderingTypes.h"

// Draws a game's world as the game sees it
class LGameDrawingLibrary final
{
public: // Functions
    LGameDrawingLibrary() = delete;

    /** Draws World for Client with WorldRenderer; returns the frame drawn */
    static FRenderFrame Draw(class MApplicationClient& Client, class MWorld& World, const class SDebugDrawSubsystem* Debug,
        const class MRenderViewRegistry& Views, class MRenderer& Renderer, class MWorldRenderer& WorldRenderer, const FGameDrawOptions& Options,
        TOptional<FFrozenCulling>& Frozen);
};
