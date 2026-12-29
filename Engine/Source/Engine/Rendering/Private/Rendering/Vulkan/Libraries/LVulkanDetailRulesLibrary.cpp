#include "Rendering/Vulkan/Libraries/LVulkanDetailRulesLibrary.h"

#include "Rendering/Types/FDrawList.h"
#include "Rendering/Vulkan/Libraries/LVulkanShadowsLibrary.h"
#include "Rendering/Vulkan/Objects/MVulkanDevice.h"
#include "Rendering/Vulkan/Types/VulkanShaderTypes.h"

#include <cstring>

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
    const uint64 Bytes = static_cast<uint64>(Rules.Num()) * sizeof(FGpuDetailRule);
    TUniquePtr<FVulkanBuffer>& Buffer = Pass.GetSlot().DetailRules;
    Pass.Device->ReserveBuffer(Buffer, Bytes, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT, true, "Detail rules");
    std::memcpy(Buffer->Mapped, Rules.GetData(), Bytes);
    Pass.Device->FlushBuffer(*Buffer);
    Pass.CameraRules.Address = Buffer->Address;
    Pass.ShadowRules.Address = Buffer->Address + Bytes / 2;
    Last = MoveTemp(Rules);
}
