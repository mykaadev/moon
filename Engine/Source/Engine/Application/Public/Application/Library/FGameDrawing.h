#pragma once

#include "Application/Data/FGameDrawOptions.h"
#include "CoreMinimal.h"
#include "Rendering/Data/FRenderFrame.h"
#include "Rendering/RenderingTypes.h"

// Draws a game's world the way the game sees it, into whatever the renderer draws into: the frame with its physics
// shapes, the meshes, the game's backdrop, the sprites, the game's own drawing, then the debug shapes
//
//     FGameDrawOptions Options;
//     Options.Alpha = Application.GetFixedStepAlpha();
//     Options.PictureSize = Pixels;
//     const FRenderFrame Frame = FGameDrawing::Draw(Game, World, Debug, Views, Renderer, WorldRenderer, Options, Frozen);
class FGameDrawing final
{
public: // Functions
    FGameDrawing() = delete;

    /**
     * Draws World for Client with WorldRenderer, showing what Debug shows in its mode of Views; Frozen keeps the culling a frozen view
     * holds. Returns the frame drawn, for the UI drawn over it
     */
    static FRenderFrame Draw(class MApplicationClient& Client, class MWorld& World, const class MDebugDraw* Debug,
        const class MRenderViews& Views, class MRenderer& Renderer, class MWorldRenderer& WorldRenderer, const FGameDrawOptions& Options,
        TOptional<FFrozenCulling>& Frozen);
};
