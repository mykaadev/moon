#include "Rendering/Vulkan/Library/FVulkanAntiAliasing.h"

#include "Rendering/Data/FDrawList.h"
#include "Rendering/Library/FAntiAliasing.h"
#include "Rendering/Vulkan/FVulkanBarriers.h"
#include "Rendering/Vulkan/Library/FVulkanPipelines.h"
#include "Rendering/Vulkan/Library/FVulkanSceneDraws.h"
#include "Rendering/Vulkan/MGpuZone.h"
#include "Rendering/Vulkan/MVulkanDevice.h"
#include "Rendering/Vulkan/MVulkanFrames.h"
#include "Rendering/Vulkan/VulkanShaderTypes.h"

void FVulkanAntiAliasing::Plan(FVulkanScenePass& Pass, const MInstanceScene& Instances)
{
    const FDrawScene& Scene = *Pass.Scene;
    FVulkanViewState& State = *Pass.State;
    State.bSmoothed = IsSmoothed(Scene);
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
    if (State.HistoryStart != Scene.SmoothingStart)
    {
        State.HistoryStart = Scene.SmoothingStart;
        State.HistoryFrames = 0;
        State.ShiftFrame = 0;
    }
    State.Shift = FAntiAliasing::GetShift(State.ShiftFrame++);
    const FVector2 Size = Pass.GetViewSize();
    const FVector2 Part = Pass.GetShift() * 2.0f;
    Pass.ViewProjection = FAntiAliasing::Shift(Scene.ViewProjection, State.Shift, Size);
    Pass.Forward = Scene.View.GetForward() - Scene.View.GetPictureRight(Size) * Part.X + Scene.View.GetPictureUp(Size) * Part.Y;
}

void FVulkanAntiAliasing::WriteConstants(FVulkanScenePass& Pass, FSceneConstants& Constants)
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

void FVulkanAntiAliasing::Record(FVulkanScenePass& Pass)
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
    const FGpuAccess Used[] = {
        FGpuAccess(*Images.Light, EGpuUse::ShaderRead),
        FGpuAccess(*Images.Depth, EGpuUse::ShaderRead),
        FGpuAccess(*Images.Velocity, EGpuUse::ShaderRead),
        FGpuAccess(*State.Exposure, EGpuUse::ShaderRead),
        FGpuAccess(Last, EGpuUse::ShaderRead),
        FGpuAccess(*State.ThinMarks[State.LastHistory], EGpuUse::ShaderRead),
        FGpuAccess(Next, EGpuUse::ColorTarget),
        FGpuAccess(NextThin, EGpuUse::ColorTarget),
    };
    FVulkanBarriers::Use(Pass.Commands, Pass.Frame, Used);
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
    Constants.NearClip = FMath::Max(View.NearClip, 0.01f);
    Constants.Share = FAntiAliasing::GetShare(State.HistoryFrames);
    FVulkanPipelines::BeginRendering(Pass.Commands, VkRect2D(VkOffset2D(0, 0), Pass.Size), Next.View, VK_NULL_HANDLE,
        VK_ATTACHMENT_LOAD_OP_DONT_CARE, VkClearColorValue(), NextThin.View);
    FVulkanPipelines::SetFullViewport(Pass.Commands, Pass.Size);
    FVulkanSceneDraws::Draw(Pass, EScenePipeline::AntiAlias, Constants);
    vkCmdEndRendering(Pass.Commands);

    // The view of what was kept is drawn from the same images, so it does not change the picture it shows
    if (View.ViewMode == ESceneViewMode::History)
    {
        if (!Images.HistoryView.IsValid())
        {
            Images.HistoryView = Pass.Device->MakeTarget(Pass.Size, MVulkanScenePipelines::LightFormat, "History view");
        }
        FVulkanBarriers::Use(Pass.Commands, Pass.Frame, FGpuAccess(*Images.HistoryView, EGpuUse::ColorTarget));
        FVulkanSceneDraws::DrawOver(Pass, *Images.HistoryView, EScenePipeline::AntiAliasView, Constants, false);
        FVulkanBarriers::Use(Pass.Commands, Pass.Frame, FGpuAccess(*Images.HistoryView, EGpuUse::ShaderRead));
    }
    State.LastHistory = 1 - State.LastHistory;
    ++State.HistoryFrames;
}

void FVulkanAntiAliasing::AddAccesses(const FVulkanScenePass& Pass, TArrayView<FGpuAccess> Accesses, int32& Count)
{
    if (Pass.State->bSmoothed)
    {
        Accesses[Count++] = FGpuAccess(*Pass.Images->Velocity, EGpuUse::ColorTarget);
    }
}

bool FVulkanAntiAliasing::IsSmoothed(const FDrawScene& Scene)
{
    const ESceneViewMode Mode = Scene.View.ViewMode;
    const bool bShowsLight =
        Mode == ESceneViewMode::Lit || Mode == ESceneViewMode::ExposureFalseColor || Mode == ESceneViewMode::History;
    return Scene.bAntiAliasing && Scene.View.IsPerspective() && bShowsLight;
}

bool FVulkanAntiAliasing::ReserveImages(FVulkanScenePass& Pass)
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
    for (int32 Index = 0; Index < 2; ++Index)
    {
        Pass.Device->ReleaseLater(MoveTemp(State.History[Index]));
        Pass.Device->ReleaseLater(MoveTemp(State.ThinMarks[Index]));
        State.History[Index] = Pass.Device->MakeTarget(Pass.Size, MVulkanScenePipelines::LightFormat, "History");
        State.ThinMarks[Index] = Pass.Device->MakeTarget(Pass.Size, MVulkanScenePipelines::ThinMarkFormat, "Thin marks");
    }
    return true;
}
