#include "Rendering/Vulkan/Libraries/LVulkanAntiAliasingLibrary.h"

#include "Rendering/Libraries/LAntiAliasingLibrary.h"
#include "Rendering/Types/FDrawList.h"
#include "Rendering/Vulkan/Libraries/LVulkanBarriersLibrary.h"
#include "Rendering/Vulkan/Libraries/LVulkanPipelinesLibrary.h"
#include "Rendering/Vulkan/Libraries/LVulkanPostProcessLibrary.h"
#include "Rendering/Vulkan/Libraries/LVulkanSceneDrawsLibrary.h"
#include "Rendering/Vulkan/Objects/MGpuZone.h"
#include "Rendering/Vulkan/Objects/MVulkanDevice.h"
#include "Rendering/Vulkan/Objects/MVulkanFrames.h"
#include "Rendering/Vulkan/Types/VulkanShaderTypes.h"

/** How many pixels wide a tile is whose brightness is measured. AntiAlias.slang has the same number */
static constexpr uint32 LightTileSize = 32;

void LVulkanAntiAliasingLibrary::Plan(FVulkanScenePass& Pass, const MInstanceScene& Instances)
{
    const FDrawScene& Scene = *Pass.Scene;
    FVulkanViewState& State = *Pass.State;
    State.bSmoothed = IsSmoothed(Scene);
    State.bLightHasParticles = false;
    State.Shift = FVector2();
    if (!State.bSmoothed)
    {
        State.HistoryFrames = 0;
        return;
    }

    // A history of another size or scene holds nothing for this frame
    if (ReserveImages(Pass) || State.HistoryScene != Instances.GetSerial())
    {
        State.HistoryFrames = 0;
        State.HistoryScene = Instances.GetSerial();
    }
    State.Shift = LAntiAliasingLibrary::GetShift(State.Turn);
    const FVector2 Size = Pass.GetViewSize();
    const FVector2 Part = Pass.GetShift() * 2.0f;
    Pass.ViewProjection = LAntiAliasingLibrary::Shift(Scene.ViewProjection, State.Shift, Size);
    Pass.Forward = Scene.View.GetForward() - Scene.View.GetPictureRight(Size) * Part.X + Scene.View.GetPictureUp(Size) * Part.Y;
}

void LVulkanAntiAliasingLibrary::WriteConstants(FVulkanScenePass& Pass, FSceneConstants& Constants)
{
    const FDrawScene& Scene = *Pass.Scene;
    FVulkanViewState& State = *Pass.State;
    const FVector Eye = Scene.View.Eye;
    Constants.LastViewProjection = State.LastViewProjection.IsSet() ? State.LastViewProjection.GetValue() : Scene.ViewProjection;
    Constants.EyeMoved = State.LastViewProjection.IsSet() ? Eye - State.LastEye : FVector::Zero();
    Constants.PictureSize = Pass.GetViewSize();
    Constants.Shift = State.Shift;
    State.LastViewProjection = Scene.ViewProjection;
    State.LastEye = Eye;
}

void LVulkanAntiAliasingLibrary::Record(FVulkanScenePass& Pass)
{
    FVulkanViewState& State = *Pass.State;
    if (!State.bSmoothed)
    {
        return;
    }
    const MGpuZone Zone(*Pass.Frames, Pass.Commands, "GPU.AntiAliasing");
    const FSceneView& View = Pass.Scene->View;
    const FVector2 Size = Pass.GetViewSize();
    FVulkanSceneImages& Images = *Pass.Images;
    FVulkanImage& Last = *State.History[State.LastHistory];
    FVulkanImage& Next = *State.History[1 - State.LastHistory];
    FVulkanImage& NextThin = *State.ThinMarks[1 - State.LastHistory];
    FVulkanImage& LastTiles = *State.LightTiles[State.LastHistory];
    FVulkanImage& NextTiles = *State.LightTiles[1 - State.LastHistory];
    FAntiAliasConstants Constants;
    Constants.Scene = Pass.GetSlot().Constants->Address;
    Constants.Exposure = State.Exposure->Address;
    Constants.Forward = View.GetForward();
    Constants.Light = Images.Light->TextureIndex;
    Constants.Right = View.GetPictureRight(Size);
    Constants.Depth = Images.Depth->TextureIndex;
    Constants.Up = View.GetPictureUp(Size);
    Constants.Velocity = Images.Velocity->TextureIndex;
    Constants.History = Last.TextureIndex;
    Constants.Thin = State.ThinMarks[State.LastHistory]->TextureIndex;
    Constants.Tiles = NextTiles.TextureIndex;
    Constants.LastTiles = LastTiles.TextureIndex;
    Constants.NearClip = LMathLibrary::Max(View.NearClip, 0.01f);
    Constants.Share = LAntiAliasingLibrary::GetShare(State.HistoryFrames);

    // How bright this frame is around each place, before anything of the frames before goes into it
    const FGpuAccess Measured[] = {
        FGpuAccess(*Images.Light, EGpuUse::ShaderRead),
        FGpuAccess(*Images.Depth, EGpuUse::ShaderRead),
        FGpuAccess(*Images.Velocity, EGpuUse::ShaderRead),
        FGpuAccess(*State.Exposure, EGpuUse::ShaderRead),
        FGpuAccess(LastTiles, EGpuUse::ShaderRead),
        FGpuAccess(NextTiles, EGpuUse::ColorTarget),
    };
    LVulkanBarriersLibrary::Use(Pass.Commands, Pass.Frame, Measured);
    LVulkanSceneDrawsLibrary::DrawOver(Pass, NextTiles, EScenePipeline::AntiAliasTiles, Constants, false);

    const FGpuAccess Used[] = {
        FGpuAccess(Last, EGpuUse::ShaderRead),
        FGpuAccess(*State.ThinMarks[State.LastHistory], EGpuUse::ShaderRead),
        FGpuAccess(NextTiles, EGpuUse::ShaderRead),
        FGpuAccess(Next, EGpuUse::ColorTarget),
        FGpuAccess(NextThin, EGpuUse::ColorTarget),
    };
    LVulkanBarriersLibrary::Use(Pass.Commands, Pass.Frame, Used);
    LVulkanPipelinesLibrary::BeginRendering(Pass.Commands, VkRect2D(VkOffset2D(0, 0), Pass.Size), Next.View, VK_NULL_HANDLE,
        VK_ATTACHMENT_LOAD_OP_DONT_CARE, VkClearColorValue(), NextThin.View);
    LVulkanPipelinesLibrary::SetFullViewport(Pass.Commands, Pass.Size);
    LVulkanSceneDrawsLibrary::Draw(Pass, EScenePipeline::AntiAlias, Constants);
    vkCmdEndRendering(Pass.Commands);

    // The views of the smoothing are drawn from the same images, so they do not change the picture they show
    if (View.Look.Smoothing != ESmoothingView::None)
    {
        if (!Images.SmoothingView.IsValid())
        {
            Images.SmoothingView = Pass.Device->MakeTarget(Pass.Size, MVulkanScenePipelines::LightFormat, "Smoothing view");
        }
        const EScenePipeline Pipeline = View.Look.Smoothing == ESmoothingView::Thin ? EScenePipeline::AntiAliasThin : EScenePipeline::AntiAliasView;
        LVulkanBarriersLibrary::Use(Pass.Commands, Pass.Frame, FGpuAccess(*Images.SmoothingView, EGpuUse::ColorTarget));
        LVulkanSceneDrawsLibrary::DrawOver(Pass, *Images.SmoothingView, Pipeline, Constants, false);
        LVulkanBarriersLibrary::Use(Pass.Commands, Pass.Frame, FGpuAccess(*Images.SmoothingView, EGpuUse::ShaderRead));
    }
    LVulkanPostProcessLibrary::ProbeSeen(Pass);
    State.LastHistory = 1 - State.LastHistory;
    ++State.HistoryFrames;
}

void LVulkanAntiAliasingLibrary::AddAccesses(const FVulkanScenePass& Pass, TArrayView<FGpuAccess> Accesses, int32& Count)
{
    if (Pass.State->bSmoothed)
    {
        Accesses[Count++] = FGpuAccess(*Pass.Images->Velocity, EGpuUse::ColorTarget);
    }
}

bool LVulkanAntiAliasingLibrary::IsSmoothed(const FDrawScene& Scene)
{
    return Scene.Settings.bAntiAliasing && Scene.View.IsPerspective() && Scene.View.Look.Surfaces == EViewSurfaces::Lit;
}

bool LVulkanAntiAliasingLibrary::ReserveImages(FVulkanScenePass& Pass)
{
    FVulkanViewState& State = *Pass.State;
    FVulkanSceneImages& Images = *Pass.Images;
    if (!Images.Velocity.IsValid())
    {
        Images.Velocity = Pass.Device->MakeTarget(Pass.Size, MVulkanScenePipelines::VelocityFormat, "Velocity");
    }
    if (State.History[0].IsValid() && State.History[0]->Extent.width == Pass.Size.width
        && State.History[0]->Extent.height == Pass.Size.height)
    {
        return false;
    }
    const VkExtent2D Tiles = VkExtent2D((Pass.Size.width + LightTileSize - 1) / LightTileSize, (Pass.Size.height + LightTileSize - 1) / LightTileSize);
    for (int32 Index = 0; Index < 2; ++Index)
    {
        Pass.Device->ReleaseLater(MoveTemp(State.LightTiles[Index]));
        State.LightTiles[Index] = Pass.Device->MakeTarget(Tiles, MVulkanScenePipelines::LightTileFormat, "Light tiles");
        Pass.Device->ReleaseLater(MoveTemp(State.History[Index]));
        Pass.Device->ReleaseLater(MoveTemp(State.ThinMarks[Index]));
        State.History[Index] = Pass.Device->MakeTarget(Pass.Size, MVulkanScenePipelines::LightFormat, "History", VK_IMAGE_USAGE_TRANSFER_SRC_BIT);
        State.ThinMarks[Index] = Pass.Device->MakeTarget(Pass.Size, MVulkanScenePipelines::ThinMarkFormat, "Thin marks");
    }
    return true;
}
