#include "Rendering/Vulkan/Libraries/LVulkanDetailRulesLibrary.h"

#include "Rendering/Types/FDrawList.h"
#include "Rendering/Vulkan/Libraries/LVulkanShadowsLibrary.h"
#include "Rendering/Vulkan/Objects/MVulkanDevice.h"
#include "Rendering/Vulkan/Types/VulkanShaderTypes.h"

void LVulkanDetailRulesLibrary::Plan(FVulkanScenePass& Pass)
{
    // First those of the camera, then those of the shadows
    const FDrawScene& Scene = *Pass.Scene;
    const float CasterTexels = LVulkanShadowsLibrary::GetCasterTexels(Scene);
    const int32 Count = Scene.Detail.Num();
    TArray<FGpuDetailRule> Rules;
    Rules.SetNum(Count * 2);
    Pass.CameraRules.LeastSize = LMathLibrary::MaxFloat;
    Pass.ShadowRules.LeastSize = LMathLibrary::MaxFloat;
    for (int32 Index = 0; Index < Count; ++Index)
    {
        const FDetailValues& Values = Scene.Detail[Index];
        FGpuDetailRule& Camera = Rules[Index];
        Camera.Error = Scene.Settings.DetailError * Values.Camera.Error;
        Camera.LeastSize = Values.Camera.LeastSize;
        FGpuDetailRule& Shadow = Rules[Count + Index];
        Shadow.Error = CasterTexels * Values.Shadows.Error;
        Shadow.LeastSize = Values.Shadows.LeastSize;
        Shadow.Motion = Values.ShadowMotion;
        Shadow.TakesTurns = Values.bShadowsTakeTurns ? 1u : 0u;
        Pass.CameraRules.LeastSize = LMathLibrary::Min(Pass.CameraRules.LeastSize, Camera.LeastSize);
        Pass.ShadowRules.LeastSize = LMathLibrary::Min(Pass.ShadowRules.LeastSize, Shadow.LeastSize);
    }

    // What is drawn already follows the old ones
    TArray<FGpuDetailRule>& Last = Pass.State->Rules;
    Pass.bNewShadowRules = Last.Num() != Rules.Num();
    for (int32 Index = Count; Index < Rules.Num() && !Pass.bNewShadowRules; ++Index)
    {
        Pass.bNewShadowRules = !(Last[Index] == Rules[Index]);
    }
    Pass.CameraRules.Address = Pass.Device->WriteBuffer<FGpuDetailRule>(Pass.GetSlot().DetailRules, Rules, "Detail rules");
    Pass.ShadowRules.Address = Pass.CameraRules.Address + static_cast<uint64>(Count) * sizeof(FGpuDetailRule);
    Last = MoveTemp(Rules);
}
