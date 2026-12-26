#include "Rendering/Vulkan/Libraries/LVulkanWindLibrary.h"

#include "Rendering/Libraries/LShadowPagesLibrary.h"
#include "Rendering/Libraries/LWindFieldLibrary.h"
#include "Rendering/Types/FDrawList.h"
#include "Rendering/Vulkan/Objects/MVulkanAssetStore.h"
#include "Rendering/Vulkan/Objects/MGpuZone.h"
#include "Rendering/Vulkan/Libraries/LVulkanBarriersLibrary.h"
#include "Rendering/Vulkan/Objects/MVulkanDevice.h"
#include "Rendering/Vulkan/Objects/MVulkanScenePipelines.h"
#include "Rendering/Vulkan/Types/VulkanShaderTypes.h"

#include <cstring>

// How many frames a level of shadow pages waits at the most before it follows what sways again
static constexpr int32 MostFramesWaited = 64;

struct LVulkanWindLibrary::FUpload final
{
    /** The wind now and when the view was last drawn, the sources of each, and what pushes plants aside */
    FWindConstants Constants;
    FWindSource Sources[2][FRenderWind::MaxSources];
    FRenderPusher Pushers[FRenderWind::MaxPushers];
};

void LVulkanWindLibrary::Plan(FVulkanScenePass& Pass, const MInstanceScene& Instances)
{
    FVulkanViewState& State = *Pass.State;
    Pass.LastWind = State.LastWind;
    State.LastWind = Pass.Scene->View.Wind;
    if (!State.LastWind.IsSet() || Instances.GetSwaying().IsEmpty())
    {
        State.Pushes.Held = 0;
        return;
    }
    const FRenderWind& Now = State.LastWind.GetValue();
    const FRenderWind Last = Pass.LastWind.Get(Now);
    TUniquePtr<FVulkanBuffer>& Buffer = Pass.GetSlot().Wind;
    Pass.Device->ReserveBuffer(Buffer, sizeof(FUpload), VK_BUFFER_USAGE_STORAGE_BUFFER_BIT, true, "Wind");
    MakePushes(Pass, Now, Last, Buffer->Address + offsetof(FUpload, Pushers));

    FUpload Upload;
    const VkDeviceAddress Sources = Buffer->Address + offsetof(FUpload, Sources);
    Upload.Constants.Now = MakeState(Now, Upload.Sources[0], Sources);
    Upload.Constants.Last = MakeState(Last, Upload.Sources[1], Sources + sizeof(Upload.Sources[0]));
    Upload.Constants.Materials = Pass.Meshes->GetMaterialBuffer().Address;
    for (int32 Index = 0; Index < LMathLibrary::Min(Now.Pushers.Num(), FRenderWind::MaxPushers); ++Index)
    {
        Upload.Pushers[Index] = Now.Pushers[Index];
        Upload.Pushers[Index].Place = Now.Pushers[Index].Place - Now.Origin;
    }
    const FVulkanPushMap& Map = State.Pushes;
    for (int32 Back = 0; Back < Map.Held; ++Back)
    {
        const int32 Index = Map.Current ^ Back;
        FWindState& Wind = Back == 0 ? Upload.Constants.Now : Upload.Constants.Last;
        Wind.Pushes = Map.Maps[Index]->Address;
        Wind.FirstPush[0] = Map.First[Index][0];
        Wind.FirstPush[1] = Map.First[Index][1];
    }
    std::memcpy(Buffer->Mapped, &Upload, sizeof(Upload));
    Pass.Device->FlushBuffer(*Buffer);
    Pass.Wind = Buffer->Address;
    Pass.WindStrength = LWindFieldLibrary::GetMostStrength(Now) + (Map.Held > 0 ? LWindFieldLibrary::PushStrength : 0.0f);
}

void LVulkanWindLibrary::MakePushes(FVulkanScenePass& Pass, const FRenderWind& Now, const FRenderWind& Last, VkDeviceAddress Pushers)
{
    FVulkanPushMap& Map = Pass.State->Pushes;
    const float Passed = GetPassed(Now, Last);
    Map.Quiet = Now.Pushers.IsEmpty() ? Map.Quiet + Passed : 0.0f;
    if (Now.Pushers.IsEmpty() && (Map.Held == 0 || Map.Quiet > PushLasts))
    {
        Map.Held = 0;
        return;
    }
    if (Passed == 0.0f)
    {
        // While time stands still, what was moved by hand leaves no trail
        if (Map.Held > 0 && Now.Pushers == Last.Pushers)
        {
            Map.Held = 1;
            return;
        }
        Map.Held = 0;
    }

    // Around the eye
    const bool bKept = Map.Held > 0;
    Map.Current ^= 1;
    const int32 Other = Map.Current ^ 1;
    TUniquePtr<FVulkanBuffer>& Made = Map.Maps[Map.Current];
    Pass.Device->ReserveBuffer(Made, PushMapBytes, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT, false, "Pushed plants");
    const FVector Eye = Pass.Scene->View.Eye - Now.Origin;
    Map.First[Map.Current][0] = static_cast<int32>(LMathLibrary::Floor(Eye.X / PushCellSize)) - PushCells / 2;
    Map.First[Map.Current][1] = static_cast<int32>(LMathLibrary::Floor(Eye.Y / PushCellSize)) - PushCells / 2;

    FPushConstants Constants;
    Constants.Pushers = Pushers;
    Constants.PusherCount = static_cast<uint32>(LMathLibrary::Min(Now.Pushers.Num(), FRenderWind::MaxPushers));
    Constants.Kept = LMathLibrary::Exp(-Passed / PushFades);
    Constants.Now = Made->Address;
    std::memcpy(Constants.First, Map.First[Map.Current], sizeof(Constants.First));
    if (bKept)
    {
        Constants.Last = Map.Maps[Other]->Address;
        std::memcpy(Constants.LastFirst, Map.First[Other], sizeof(Constants.LastFirst));
    }
    else
    {
        Map.Min = FVector2(LMathLibrary::MaxFloat, LMathLibrary::MaxFloat);
        Map.Max = FVector2(-LMathLibrary::MaxFloat, -LMathLibrary::MaxFloat);
    }
    for (const FRenderPusher& Pusher : Now.Pushers)
    {
        const FVector Place = Pusher.Place - Now.Origin;
        Map.Min.X = LMathLibrary::Min(Map.Min.X, Place.X - Pusher.Radius);
        Map.Min.Y = LMathLibrary::Min(Map.Min.Y, Place.Y - Pusher.Radius);
        Map.Max.X = LMathLibrary::Max(Map.Max.X, Place.X + Pusher.Radius);
        Map.Max.Y = LMathLibrary::Max(Map.Max.Y, Place.Y + Pusher.Radius);
    }
    Map.Held = bKept ? 2 : 1;

    const MGpuZone Zone(*Pass.Frames, Pass.Commands, "GPU.PushPlants");
    LVulkanBarriersLibrary::Use(Pass.Commands, Pass.Frame, FGpuAccess(*Made, EGpuUse::ShaderWrite));
    Pass.Pipelines->Bind(Pass.Commands, EScenePipeline::PushPlants);
    Pass.Pipelines->PushConstants(Pass.Commands, Constants);
    vkCmdDispatch(Pass.Commands, PushCells / 8, PushCells / 8, 1);
    LVulkanBarriersLibrary::Use(Pass.Commands, Pass.Frame, FGpuAccess(*Made, EGpuUse::VertexRead));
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
    if (Wind.IsSet() && Pass.LastWind.IsSet())
    {
        AddDisturbed(Pass, Instances, Wind.GetValue(), Pass.LastWind.GetValue(), Changed);
        Shadows.FirstSwaying = Changed.Num();
    }

    // A wind that was changed by hand while no time passed, or that came or went, is followed everywhere at once
    const FRenderWind Now = Wind.Get(FRenderWind());
    const FRenderWind Last = Pass.LastWind.Get(FRenderWind());
    const float Passed = GetPassed(Now, Last);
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

void LVulkanWindLibrary::AddDisturbed(const FVulkanScenePass& Pass, const MInstanceScene& Instances, const FRenderWind& Now,
    const FRenderWind& Last, TArray<MInstanceScene::FSphere>& Changed)
{
    TArray<FRenderWindSource> Sources;
    if (Now.Sources != Last.Sources)
    {
        Sources.Append(Now.Sources);
        Sources.Append(Last.Sources);
    }
    const FVulkanPushMap& Map = Pass.State->Pushes;
    if (Sources.IsEmpty() && Map.Held == 0)
    {
        return;
    }
    const TArrayView<const MInstanceScene::FPrimitive> Primitives = Instances.GetPrimitives();
    for (const MInstanceScene::FSwaying& Caster : Instances.GetSwaying())
    {
        const MInstanceScene::FPrimitive& Primitive = Primitives[Caster.Primitive];
        if ((Primitive.Flags & MInstanceScene::FlagCastsShadows) == 0)
        {
            continue;
        }
        const FVector Center = FVector(Primitive.Sphere[0], Primitive.Sphere[1], Primitive.Sphere[2]);
        const float Radius = Primitive.Sphere[3];
        const FVector2 Ground = FVector2(Center.X - Now.Origin.X, Center.Y - Now.Origin.Y);
        const bool bPushed = Map.Held > 0 && Ground.X + Radius > Map.Min.X && Ground.X - Radius < Map.Max.X
            && Ground.Y + Radius > Map.Min.Y && Ground.Y - Radius < Map.Max.Y;
        const bool bBlown = Sources.ContainsByPredicate([&Center, Radius](const FRenderWindSource& Source)
        {
            return (Source.Place - Center).Length() < Source.Radius + Radius;
        });
        if (bPushed || bBlown)
        {
            MInstanceScene::FSphere& Sphere = Changed.Emplace();
            Sphere.Center = Center;
            Sphere.Radius = Radius + Instances.GetFarthest(Caster);
        }
    }
}

float LVulkanWindLibrary::GetPassed(const FRenderWind& Now, const FRenderWind& Last)
{
    const float Passed = Now.Time - Last.Time;
    return Passed < 0.0f ? Passed + FRenderWind::TimeAround : Passed;
}

FWindState LVulkanWindLibrary::MakeState(const FRenderWind& Wind, FWindSource* OutSources, VkDeviceAddress Sources)
{
    FWindState State;
    State.Direction = Wind.Direction;
    State.Drift = Wind.Drift;
    State.Origin = FVector2(Wind.Origin.X, Wind.Origin.Y);
    State.OriginHeight = Wind.Origin.Z;
    State.Speed = Wind.Speed;
    State.Gusts = Wind.Gusts;
    State.GustSize = Wind.GustSize;
    State.Time = Wind.Time;
    State.Sources = Sources;
    State.SourceCount = static_cast<uint32>(LMathLibrary::Min(Wind.Sources.Num(), FRenderWind::MaxSources));
    for (uint32 Index = 0; Index < State.SourceCount; ++Index)
    {
        const FRenderWindSource& From = Wind.Sources[static_cast<int32>(Index)];
        FWindSource& To = OutSources[Index];
        To.Place = From.Place;
        To.Radius = From.Radius;
        To.Direction = From.Direction;
        To.Speed = From.Speed;
        To.Flow = static_cast<uint32>(From.Flow);
    }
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
