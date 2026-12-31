#include "Rendering/Vulkan/Libraries/LVulkanWindLibrary.h"

#include "Rendering/Libraries/LStaticMeshesLibrary.h"
#include "Rendering/Types/FDrawList.h"
#include "Rendering/Vulkan/Objects/MGpuZone.h"
#include "Rendering/Vulkan/Libraries/LVulkanBarriersLibrary.h"
#include "Rendering/Vulkan/Objects/MVulkanDevice.h"
#include "Rendering/Vulkan/Objects/MVulkanScenePipelines.h"
#include "Rendering/Vulkan/Types/VulkanShaderTypes.h"

#include <cstring>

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
    State.ShownWind = 0;

    // When a wind starts or ends, nothing tells how far that moves what sways
    const bool bSways = !Instances.GetSwayKinds().IsEmpty();
    Pass.bMovesOnGpu = Pass.bMovesOnGpu || (bSways && !(State.LastWind == Pass.LastWind));
    Pass.bLostOnGpu = Pass.bLostOnGpu || (bSways && State.LastWind.IsSet() != Pass.LastWind.IsSet());

    // The overlays show the wind also where nothing sways, but then nothing else needs it
    const bool bShown = !Pass.Scene->WindView.IsEmpty();
    if (!State.LastWind.IsSet() || (!bSways && !bShown))
    {
        State.Pushes.Held = 0;
        return;
    }
    const FRenderWind& Now = State.LastWind.GetValue();
    const FRenderWind Last = Pass.LastWind.Get(Now);
    const TArrayView<const MInstanceScene::FSwayKind> Kinds = Instances.GetSwayKinds();
    const uint64 KindBytes = static_cast<uint64>(Kinds.Num()) * sizeof(FGpuSwayKind);
    const TArrayView<const MInstanceScene::FBatch> Batches = Instances.GetBatches();
    if (bSways)
    {
        Pass.Device->ReserveBuffer(State.SwayForces, static_cast<uint64>(Pass.PrimitiveCount) * sizeof(FGpuSwayForce),
            VK_BUFFER_USAGE_STORAGE_BUFFER_BIT, false, "What moves plants");
        Pass.SwayForces = State.SwayForces->Address;
    }
    TUniquePtr<FVulkanBuffer>& Buffer = Pass.GetSlot().Wind;
    Pass.Device->ReserveBuffer(Buffer, sizeof(FUpload) + KindBytes + static_cast<uint64>(Batches.Num()) * sizeof(FGpuSway), VK_BUFFER_USAGE_STORAGE_BUFFER_BIT, true, "Wind");
    MakePushes(Pass, Now, Last, Buffer->Address + offsetof(FUpload, Pushers));

    FUpload Upload;
    const VkDeviceAddress Sources = Buffer->Address + offsetof(FUpload, Sources);
    Upload.Constants.Now = MakeState(Now, Upload.Sources[0], Sources);
    Upload.Constants.Last = MakeState(Last, Upload.Sources[1], Sources + sizeof(Upload.Sources[0]));
    Upload.Constants.Kinds = Buffer->Address + sizeof(FUpload);
    Upload.Constants.Sways = Upload.Constants.Kinds + KindBytes;
    Upload.Constants.Forces = Pass.SwayForces;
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
        Wind.PushCells = Map.Cells;
        Wind.PushCellSize = Map.CellSize;
    }
    HoldGrids(Pass, Now, Last, Upload.Constants.Now, Upload.Constants.Last);
    std::memcpy(Buffer->Mapped, &Upload, sizeof(Upload));
    FGpuSwayKind* const Written = reinterpret_cast<FGpuSwayKind*>(static_cast<uint8*>(Buffer->Mapped) + sizeof(Upload));
    for (int32 Index = 0; Index < Kinds.Num(); ++Index)
    {
        Written[Index].Stands = LStaticMeshesLibrary::MakeSway(Kinds[Index].Most[0]);
        Written[Index].Hangs = LStaticMeshesLibrary::MakeSway(Kinds[Index].Most[1]);
    }
    FGpuSway* const Sways = reinterpret_cast<FGpuSway*>(static_cast<uint8*>(Buffer->Mapped) + sizeof(Upload) + KindBytes);
    for (int32 Index = 0; Index < Batches.Num(); ++Index)
    {
        Sways[Index] = LStaticMeshesLibrary::MakeSway(Batches[Index].Run.Wind);
    }
    Pass.Device->FlushBuffer(*Buffer);
    State.ShownWind = bShown ? Buffer->Address : 0;
    if (bSways)
    {
        Pass.Wind = Buffer->Address;
        MakeForces(Pass, Now, Last);
    }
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
    SetPushRange(Map, Now.PushRange);
    const bool bKept = Map.Held > 0;
    Map.Current ^= 1;
    const int32 Other = Map.Current ^ 1;
    TUniquePtr<FVulkanBuffer>& Made = Map.Maps[Map.Current];
    Pass.Device->ReserveBuffer(Made, static_cast<uint64>(Map.Cells) * Map.Cells * 16 + static_cast<uint64>(Map.Cells) * Map.Cells / 64 * 8, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT, false, "Pushed plants");
    const FVector Eye = Pass.Scene->View.Eye - Now.Origin;
    Map.First[Map.Current][0] = static_cast<int32>(LMathLibrary::Floor(Eye.X / Map.CellSize)) - Map.Cells / 2;
    Map.First[Map.Current][1] = static_cast<int32>(LMathLibrary::Floor(Eye.Y / Map.CellSize)) - Map.Cells / 2;

    FPushConstants Constants;
    Constants.Pushers = Pushers;
    Constants.PusherCount = static_cast<uint32>(LMathLibrary::Min(Now.Pushers.Num(), FRenderWind::MaxPushers));
    Constants.Kept = LMathLibrary::Exp(-Passed / PushFades);
    Constants.Now = Made->Address;
    Constants.Cells = Map.Cells;
    Constants.CellSize = Map.CellSize;
    std::memcpy(Constants.First, Map.First[Map.Current], sizeof(Constants.First));
    if (bKept)
    {
        Constants.Last = Map.Maps[Other]->Address;
        std::memcpy(Constants.LastFirst, Map.First[Other], sizeof(Constants.LastFirst));
    }
    Map.Held = bKept ? 2 : 1;

    const MGpuZone Zone(*Pass.Frames, Pass.Commands, "GPU.PushPlants");
    LVulkanBarriersLibrary::Use(Pass.Commands, Pass.Frame, FGpuAccess(*Made, EGpuUse::ShaderWrite));
    Pass.Pipelines->Bind(Pass.Commands, EScenePipeline::PushPlants);
    Pass.Pipelines->PushConstants(Pass.Commands, Constants);
    vkCmdDispatch(Pass.Commands, static_cast<uint32>(Map.Cells / 8), static_cast<uint32>(Map.Cells / 8), 1);
    LVulkanBarriersLibrary::Use(Pass.Commands, Pass.Frame, FGpuAccess(*Made, EGpuUse::VertexRead));
}

void LVulkanWindLibrary::HoldGrids(
    FVulkanScenePass& Pass, const FRenderWind& Now, const FRenderWind& Last, FWindState& OutNow, FWindState& OutLast)
{
    static constexpr int32 Count = FVulkanWindGrids::Count;
    static constexpr uint64 GroundBytes = sizeof(float) * FWindGrid::Columns;
    static constexpr uint64 ChangeBytes = sizeof(FWindGrid::FChange) * FWindGrid::Cells;
    static constexpr uint64 GridBytes = sizeof(FWindGridHead) + GroundBytes + ChangeBytes;
    FVulkanWindGrids& Grids = Pass.State->WindGrids;
    const TSharedPtr<const FWindGrid>* const Wanted[Count] = {&Now.Grids[0], &Now.Grids[1], &Last.Grids[0], &Last.Grids[1]};
    VkDeviceAddress* const Found[Count] = {&OutNow.Grids[0], &OutNow.Grids[1], &OutLast.Grids[0], &OutLast.Grids[1]};
    OutNow.GridShare = Now.GridShare;
    OutLast.GridShare = Last.GridShare;

    // What nobody asks for any more makes room
    int32 Missing = 0;
    for (TSharedPtr<const FWindGrid>& Held : Grids.Held)
    {
        bool bWanted = false;
        for (const TSharedPtr<const FWindGrid>* const Each : Wanted)
        {
            bWanted = bWanted || *Each == Held;
        }
        if (!bWanted)
        {
            Held.Reset();
        }
    }
    for (int32 Index = 0; Index < Count; ++Index)
    {
        const TSharedPtr<const FWindGrid>& Grid = *Wanted[Index];
        if (!Grid.IsValid())
        {
            continue;
        }
        int32 Place = 0;
        while (Place < Count && Grids.Held[Place] != Grid)
        {
            ++Place;
        }
        if (Place == Count)
        {
            for (Place = 0; Grids.Held[Place].IsValid();)
            {
                ++Place;
            }
            Grids.Held[Place] = Grid;
            TUniquePtr<FVulkanBuffer>& Buffer = Grids.Buffers[Place];
            Pass.Device->ReserveBuffer(Buffer, GridBytes, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT, false, "Wind around solid things");
            TUniquePtr<FVulkanBuffer>& Staging = Pass.GetSlot().WindGrids;
            Pass.Device->ReserveBuffer(Staging, GridBytes * Count, VK_BUFFER_USAGE_TRANSFER_SRC_BIT, true, "New wind around solid things");
            const uint64 Offset = GridBytes * static_cast<uint64>(Missing++);
            uint8* const Written = static_cast<uint8*>(Staging->Mapped) + Offset;
            const uint64 UsedBytes = sizeof(FWindGrid::FChange) * static_cast<uint64>(Grid->Changes.Num());
            FWindGridHead Head;
            Head.First[0] = Grid->First[0];
            Head.First[1] = Grid->First[1];
            Head.Most = Grid->Most;
            Head.Floors = Grid->UsedFloors;
            std::memcpy(Written, &Head, sizeof(Head));
            std::memcpy(Written + sizeof(Head), Grid->Ground.GetData(), GroundBytes);
            std::memcpy(Written + sizeof(Head) + GroundBytes, Grid->Changes.GetData(), UsedBytes);
            LVulkanBarriersLibrary::Use(Pass.Commands, Pass.Frame, FGpuAccess(*Buffer, EGpuUse::TransferWrite));
            const VkBufferCopy Region = VkBufferCopy(Offset, 0, sizeof(Head) + GroundBytes + UsedBytes);
            vkCmdCopyBuffer(Pass.Commands, Staging->Buffer, Buffer->Buffer, 1, &Region);
            LVulkanBarriersLibrary::Use(Pass.Commands, Pass.Frame, FGpuAccess(*Buffer, EGpuUse::ShaderRead));
        }
        *Found[Index] = Grids.Buffers[Place]->Address;
    }
    if (Missing > 0)
    {
        Pass.Device->FlushBuffer(*Pass.GetSlot().WindGrids);
    }
}

void LVulkanWindLibrary::MakeForces(FVulkanScenePass& Pass, const FRenderWind& Now, const FRenderWind& Last)
{
    FVulkanViewState& State = *Pass.State;
    const uint64 Count = static_cast<uint64>(Pass.PrimitiveCount);
    Pass.Device->ReserveBuffer(
        State.Movements, Count * sizeof(FGpuMovement), VK_BUFFER_USAGE_STORAGE_BUFFER_BIT, false, "What the GPU moves");

    Pass.Movements = State.Movements->Address;

    // A wind that was changed by hand while no time passed is followed everywhere at once
    FSwayForceConstants Constants;
    Constants.Wind = Pass.Wind;
    Constants.Primitives = Pass.Gpu->Primitives->Address;
    Constants.Forces = State.SwayForces->Address;
    Constants.Movements = Pass.Movements;
    Constants.Count = static_cast<uint32>(Count);
    Constants.Passed = GetPassed(Now, Last);
    Constants.Jumped = Constants.Passed == 0.0f && !(Now == Last) ? 1u : 0u;

    const MGpuZone Zone(*Pass.Frames, Pass.Commands, "GPU.SwayForce");
    const FGpuAccess Written[] = {FGpuAccess(*State.SwayForces, EGpuUse::ShaderWrite),
        FGpuAccess(*State.Movements, EGpuUse::ShaderWrite), FGpuAccess(*Pass.Gpu->Primitives, EGpuUse::ShaderRead)};
    LVulkanBarriersLibrary::Use(Pass.Commands, Pass.Frame, Written);
    Pass.Bind(EScenePipeline::SwayForce);
    Pass.Pipelines->PushConstants(Pass.Commands, Constants);
    vkCmdDispatch(Pass.Commands, (Constants.Count + 63) / 64, 1, 1);
    const FGpuAccess Read[] = {
        FGpuAccess(*State.SwayForces, EGpuUse::VertexRead), FGpuAccess(*State.Movements, EGpuUse::ShaderRead)};
    LVulkanBarriersLibrary::Use(Pass.Commands, Pass.Frame, Read);
}

void LVulkanWindLibrary::SetPushRange(FVulkanPushMap& Map, float Range)
{
    const float Reach = LMathLibrary::Clamp(Range, FRenderWind::LeastPushRange, FRenderWind::MostPushRange);
    int32 Cells = LeastPushCells;
    while (static_cast<float>(Cells / 2) * LargestPushCell < Reach)
    {
        Cells *= 2;
    }
    const float CellSize = Reach / static_cast<float>(Cells / 2);
    if (Map.Cells != Cells || Map.CellSize != CellSize)
    {
        Map.Cells = Cells;
        Map.CellSize = CellSize;
        Map.Held = 0;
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
