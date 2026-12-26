#include "Rendering/Vulkan/Libraries/LVulkanWindLibrary.h"

#include "Rendering/Libraries/LShadowPagesLibrary.h"
#include "Rendering/Libraries/LWindFieldLibrary.h"
#include "Rendering/Types/FDrawList.h"
#include "Rendering/Vulkan/Objects/MVulkanAssetStore.h"
#include "Rendering/Vulkan/Objects/MVulkanDevice.h"
#include "Rendering/Vulkan/Types/VulkanShaderTypes.h"

#include <cstring>

// How many frames a level of shadow pages waits at the most before it follows what sways again
static constexpr int32 MostFramesWaited = 64;

void LVulkanWindLibrary::Plan(FVulkanScenePass& Pass, const MInstanceScene& Instances)
{
    FVulkanViewState& State = *Pass.State;
    Pass.LastWind = State.LastWind;
    State.LastWind = Pass.Scene->View.Wind;
    if (!State.LastWind.IsSet() || Instances.GetSwaying().IsEmpty())
    {
        return;
    }
    const FRenderWind& Now = State.LastWind.GetValue();
    FWindConstants Constants;
    Constants.Now = MakeState(Now);
    Constants.Last = MakeState(Pass.LastWind.Get(Now));
    Constants.Materials = Pass.Meshes->GetMaterialBuffer().Address;
    TUniquePtr<FVulkanBuffer>& Buffer = Pass.GetSlot().Wind;
    Pass.Device->ReserveBuffer(Buffer, sizeof(Constants), VK_BUFFER_USAGE_STORAGE_BUFFER_BIT, true, "Wind");
    std::memcpy(Buffer->Mapped, &Constants, sizeof(Constants));
    Pass.Device->FlushBuffer(*Buffer);
    Pass.Wind = Buffer->Address;
    Pass.WindStrength = LWindFieldLibrary::GetMostStrength(Now);
}

void LVulkanWindLibrary::AddCasters(const FVulkanScenePass& Pass, const MInstanceScene& Instances, FVulkanShadowFrame& Shadows,
    TArray<MInstanceScene::FSphere>& Changed)
{
    Shadows.FirstSwaying = Changed.Num();
    const TOptional<FRenderWind>& Wind = Pass.State->LastWind;
    const TArrayView<const MInstanceScene::FSwaying> Swaying = Instances.GetSwaying();
    if (Swaying.IsEmpty() || Wind == Pass.LastWind)
    {
        return;
    }

    // A wind that was changed by hand while no time passed, or that came or went, is followed everywhere at once
    const FRenderWind Now = Wind.Get(FRenderWind());
    const FRenderWind Last = Pass.LastWind.Get(FRenderWind());
    float Passed = Now.Time - Last.Time;
    Passed += Passed < 0.0f ? FRenderWind::TimeAround : 0.0f;
    const bool bJumped = !Wind.IsSet() || !Pass.LastWind.IsSet() || Passed == 0.0f;
    float Fastest = 0.0f;
    if (!bJumped)
    {
        for (const MInstanceScene::FSwaying& Caster : Swaying)
        {
            Fastest = LMathLibrary::Max(Fastest, Instances.GetFastest(Now, Caster));
        }
    }
    Shadows.SwayingLevels = bJumped ? ~0u : GetLevels(Pass, Shadows.LevelCount, Fastest * Passed);
    if (Shadows.SwayingLevels == 0)
    {
        return;
    }
    const TArrayView<const MInstanceScene::FPrimitive> Primitives = Instances.GetPrimitives();
    for (const MInstanceScene::FSwaying& Caster : Swaying)
    {
        const MInstanceScene::FPrimitive& Primitive = Primitives[Caster.Primitive];
        if ((Primitive.Flags & MInstanceScene::FlagCastsShadows) != 0)
        {
            MInstanceScene::FSphere& Sphere = Changed.Emplace();
            Sphere.Center = FVector(Primitive.Sphere[0], Primitive.Sphere[1], Primitive.Sphere[2]);
            Sphere.Radius = Primitive.Sphere[3]
                + LMathLibrary::Max(Instances.GetReach(Now, Caster), Instances.GetReach(Last, Caster));
        }
    }
}

FWindState LVulkanWindLibrary::MakeState(const FRenderWind& Wind)
{
    FWindState State;
    State.Direction = Wind.Direction;
    State.Drift = Wind.Drift;
    State.Origin = Wind.Origin;
    State.Speed = Wind.Speed;
    State.Gusts = Wind.Gusts;
    State.GustSize = Wind.GustSize;
    State.Time = Wind.Time;
    return State;
}

uint32 LVulkanWindLibrary::GetLevels(const FVulkanScenePass& Pass, int32 LevelCount, float Moved)
{
    // A level waits until half of one of its texels may have been crossed. Not all wait for the same frame
    uint32 Levels = 0;
    for (int32 Level = 0; Level < LevelCount; ++Level)
    {
        const float Frames = 0.5f * LShadowPagesLibrary::GetTexelSize(Level) / LMathLibrary::Max(Moved, 1.0e-4f);
        const uint64 Every = static_cast<uint64>(LMathLibrary::Clamp(Frames, 1.0f, static_cast<float>(MostFramesWaited)));
        Levels |= (Pass.Frame + static_cast<uint64>(Level)) % Every == 0 ? 1u << Level : 0u;
    }
    return Levels;
}
