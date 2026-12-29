#include "Rendering/Vulkan/Libraries/LVulkanWindViewLibrary.h"

#include "Rendering/Libraries/LRenderViewsLibrary.h"
#include "Rendering/Types/FDrawList.h"
#include "Rendering/Vulkan/Libraries/LVulkanPostProcessLibrary.h"
#include "Rendering/Vulkan/Libraries/LVulkanSceneDrawsLibrary.h"
#include "Rendering/Vulkan/Libraries/LVulkanShapesLibrary.h"
#include "Rendering/Vulkan/Objects/MGpuZone.h"
#include "Rendering/Vulkan/Objects/MVulkanFrames.h"
#include "Rendering/Vulkan/Objects/MVulkanScenePipelines.h"
#include "Rendering/Vulkan/Types/VulkanShaderTypes.h"

void LVulkanWindViewLibrary::AddArrows(FVulkanScenePass& Pass)
{
    const FRenderWindView& Shown = Pass.Scene->WindView;
    if ((!Shown.bArrows && !Shown.bPushes) || Pass.State->ShownWind == 0)
    {
        return;
    }
    const MGpuZone Zone(*Pass.Frames, Pass.Commands, "GPU.WindArrows");
    FWindViewConstants Constants = MakeConstants(Pass);
    Constants.Shapes = LVulkanShapesLibrary::OpenShaderShapes(Pass);
    Constants.ViewportSize = Pass.GetViewSize();
    Pass.Bind(EScenePipeline::WindArrows);
    Pass.Pipelines->PushConstants(Pass.Commands, Constants);
    vkCmdDispatch(Pass.Commands, CellGroups, CellGroups, CellSquares);
}

void LVulkanWindViewLibrary::DrawColors(FVulkanScenePass& Pass)
{
    const FRenderWindView& Shown = Pass.Scene->WindView;
    if ((!Shown.bGusts && !Shown.bPushes) || Pass.State->ShownWind == 0)
    {
        return;
    }
    const MGpuZone Zone(*Pass.Frames, Pass.Commands, "GPU.WindView");
    FWindViewConstants Constants = MakeConstants(Pass);
    Constants.ViewportSize = LVulkanSceneDrawsLibrary::SetSceneViewport(Pass);
    LVulkanSceneDrawsLibrary::Draw(Pass, EScenePipeline::WindView, Constants);
}

FWindViewConstants LVulkanWindViewLibrary::MakeConstants(FVulkanScenePass& Pass)
{
    const FRenderWindView& Shown = Pass.Scene->WindView;
    FWindViewConstants Constants;
    Constants.Wind = Pass.State->ShownWind;
    Constants.Scene = LVulkanPostProcessLibrary::WriteScene(Pass);
    Constants.ViewportPosition = Pass.Scene->ViewportPosition;
    Constants.Shown = (Shown.bArrows ? ShowArrows : 0) | (Shown.bGusts ? ShowGusts : 0) | (Shown.bPushes ? ShowPushes : 0);
    Constants.WindColor = LRenderViewsLibrary::WindColor;
    Constants.SourceColor = LRenderViewsLibrary::WindSourceColor;
    Constants.PushColor = LRenderViewsLibrary::PushColor;
    Constants.PushArrowColor = FColor::Lerp(LRenderViewsLibrary::PushColor, FColor::White(), 0.7f);
    const TArrayView<const FColor> Speeds(LRenderViewsLibrary::WindSpeedColors);
    for (int32 Index = 0; Index < Speeds.Num(); ++Index)
    {
        Constants.SpeedColors[Index] = Speeds[Index];
    }
    return Constants;
}
