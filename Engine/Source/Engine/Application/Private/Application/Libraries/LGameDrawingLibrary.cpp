#include "Application/Libraries/LGameDrawingLibrary.h"

#include "Application/Objects/MApplicationClient.h"
#include "Rendering/Libraries/LRenderFramesLibrary.h"
#include "Rendering/Libraries/LRenderViewsLibrary.h"
#include "Rendering/Objects/MRenderer.h"
#include "Rendering/Objects/MWorldRenderer.h"
#include "World/Debug/Subsystems/SDebugDrawSubsystem.h"

FRenderFrame LGameDrawingLibrary::Draw(MApplicationClient& Client, MWorld& World, const SDebugDrawSubsystem* Debug, const MRenderViewRegistry& Views,
    MRenderer& Renderer,
    MWorldRenderer& WorldRenderer, const FGameDrawOptions& Options, TOptional<FFrozenCulling>& Frozen)
{
    // The world's frame as plain data, then drawing reads only that
    FRenderFrame Frame = LRenderFramesLibrary::Build(World, Options.Alpha, Debug, &Views, Options.PostProcesses);
    LRenderViewsLibrary::FreezeCulling(Debug, World, Options.PictureSize, Frame.Scene, Frozen);
    Renderer.Clear(LRenderViewsLibrary::GetBackground(Frame.Scene.ViewMode, Renderer.GetClearColor()));
    if (Options.bEmptyCamera)
    {
        Renderer.SetCamera(FCameraView());
    }
    WorldRenderer.ApplyCamera(Frame);
    WorldRenderer.DrawMeshes(World, Frame);
    LRenderViewsLibrary::DrawFrozenCulling(Frozen, World, Renderer);
    if (Options.ProbePixel.IsSet())
    {
        Renderer.RequestLightProbe(Options.ProbePixel.GetValue());
    }

    // The game's own 2D drawing shows in the view mode too; the debug shapes draw over it as usual
    Renderer.SetViewMode(Frame.Scene.ViewMode);
    Client.OnRenderBackground(Renderer);
    WorldRenderer.LightSprites(World, Frame, Renderer.GetCamera());
    WorldRenderer.DrawSprites(Frame);
    Renderer.RunPostProcesses(Frame.FlatPostProcesses);
    Client.OnRender(Renderer);
    Renderer.SetViewMode(ESceneViewMode::Lit);
    WorldRenderer.DrawDebug(Frame);
    return Frame;
}
