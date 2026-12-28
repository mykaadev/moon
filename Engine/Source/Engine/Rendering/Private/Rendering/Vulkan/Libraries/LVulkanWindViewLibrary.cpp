#include "Rendering/Vulkan/Libraries/LVulkanWindViewLibrary.h"

#include "Rendering/Libraries/LRenderViewsLibrary.h"
#include "Rendering/Types/FDrawList.h"
#include "Rendering/Vulkan/Libraries/LVulkanPostProcessLibrary.h"
#include "Rendering/Vulkan/Libraries/LVulkanSceneDrawsLibrary.h"
#include "Rendering/Vulkan/Objects/MGpuZone.h"
#include "Rendering/Vulkan/Objects/MVulkanFrames.h"
#include "Rendering/Vulkan/Objects/MVulkanScenePipelines.h"
#include "Rendering/Vulkan/Types/VulkanShaderTypes.h"

void LVulkanWindViewLibrary::Draw(FVulkanScenePass& Pass)
{
    const FRenderWindView& Shown = Pass.Scene->WindView;
    if (Shown.IsEmpty() || Pass.State->ShownWind == 0)
    {
        return;
    }
    const MGpuZone Zone(*Pass.Frames, Pass.Commands, "GPU.WindView");
    FWindViewConstants Constants;
    Constants.Wind = Pass.State->ShownWind;
    Constants.Scene = LVulkanPostProcessLibrary::WriteScene(Pass);
    Constants.ViewportPosition = Pass.Scene->ViewportPosition;
    Constants.ViewportSize = LVulkanSceneDrawsLibrary::SetSceneViewport(Pass);
    Constants.Shown = (Shown.bArrows ? ShowArrows : 0) | (Shown.bGusts ? ShowGusts : 0) | (Shown.bPushes ? ShowPushes : 0);
    Constants.WindColor = LRenderViewsLibrary::WindColor;
    Constants.SourceColor = LRenderViewsLibrary::WindSourceColor;
    Constants.PushColor = LRenderViewsLibrary::PushColor;
    const TArrayView<const FColor> Speeds(LRenderViewsLibrary::WindSpeedColors);
    for (int32 Index = 0; Index < Speeds.Num(); ++Index)
    {
        Constants.SpeedColors[Index] = Speeds[Index];
    }
    if (Shown.bGusts || Shown.bPushes)
    {
        LVulkanSceneDrawsLibrary::Draw(Pass, EScenePipeline::WindView, Constants);
    }
    if (Shown.bArrows || Shown.bPushes)
    {
        LVulkanSceneDrawsLibrary::Draw(Pass, EScenePipeline::WindArrows, Constants, 6, ArrowCount);
    }
}
