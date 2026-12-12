#include "Application/Library/FGameDrawing.h"

#include "Application/MApplicationClient.h"
#include "Debug/MDebugDraw.h"
#include "Rendering/Library/FRenderFrames.h"
#include "Rendering/Library/FRenderViews.h"
#include "Rendering/MRenderViews.h"
#include "Rendering/MRenderer.h"
#include "Rendering/MWorldRenderer.h"

FRenderFrame FGameDrawing::Draw(MApplicationClient& Client, MWorld& World, const MDebugDraw* Debug, MRenderer& Renderer,
    MWorldRenderer& WorldRenderer, const FGameDrawOptions& Options, TOptional<FFrozenCulling>& Frozen)
{
    // The world's frame as plain data, then drawing reads only that
    FRenderFrame Frame = FRenderFrames::Build(World, Options.Alpha, Debug);
    FRenderViews::SetMode(Renderer.GetViews().FindMode(Debug != nullptr ? Debug->GetMode() : FStringView()), Frame.Scene);
    FRenderViews::FreezeCulling(Debug, World, Options.PictureSize, Frame.Scene, Frozen);
    Renderer.Clear(FRenderViews::GetBackground(Frame.Scene.ViewMode, Renderer.GetClearColor()));
    if (Options.bEmptyCamera)
    {
        Renderer.SetCamera(FCameraView());
    }
    WorldRenderer.ApplyCamera(Frame);
    WorldRenderer.DrawMeshes(World, Frame);
    FRenderViews::DrawFrozenCulling(Frozen, World, Renderer);
    if (Options.ProbePixel.IsSet())
    {
        Renderer.RequestLightProbe(Options.ProbePixel.GetValue());
    }

    // The game's own 2D drawing shows in the view mode too; the debug shapes draw over it as usual
    Renderer.SetViewMode(Frame.Scene.ViewMode);
    Client.OnRenderBackground(Renderer);
    WorldRenderer.DrawSprites(Frame);
    Client.OnRender(Renderer);
    Renderer.SetViewMode(ESceneViewMode::Lit);
    WorldRenderer.DrawDebug(Frame);
    return Frame;
}
