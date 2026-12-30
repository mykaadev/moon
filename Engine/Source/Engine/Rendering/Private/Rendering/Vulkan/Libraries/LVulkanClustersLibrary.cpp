#include "Rendering/Vulkan/Libraries/LVulkanClustersLibrary.h"

#include "Rendering/Libraries/LClusterRoomLibrary.h"
#include "Rendering/Types/FDrawList.h"
#include "Rendering/Vulkan/Libraries/LVulkanCullingLibrary.h"
#include "Rendering/Vulkan/Libraries/LVulkanSceneDrawsLibrary.h"
#include "Rendering/Vulkan/Libraries/LVulkanShadowsLibrary.h"
#include "Rendering/Vulkan/Objects/MGpuZone.h"
#include "Rendering/Vulkan/Objects/MVulkanDevice.h"
#include "Rendering/Vulkan/Objects/MVulkanFrames.h"
#include "Rendering/Vulkan/Objects/MVulkanScenePipelines.h"

#include <cstddef>
#include <cstring>

bool LVulkanClustersLibrary::HasClusters(const MInstanceScene::FBatch& Batch)
{
    return Batch.Run.ClusterCount > 0;
}

bool LVulkanClustersLibrary::IsShown(const FVulkanScenePass& Pass)
{
    return Pass.Scene->View.Look.bClusters;
}

void LVulkanClustersLibrary::Plan(FVulkanScenePass& Pass, TArrayView<const MInstanceScene::FBatch> Batches, int32 ViewCount,
    bool bSecondCamera, TArray<FDrawCommand>& Draws)
{
    FVulkanClusterPlan& Plan = Pass.Clusters;
    for (const MInstanceScene::FBatch& Batch : Batches)
    {
        Plan.bClusters = Plan.bClusters || HasClusters(Batch);
    }
    if (!Plan.bClusters && Pass.ShadowLevels == 0)
    {
        return;
    }

    // Each run asks for room for every cluster of its full meshes, as a view may see all of them; a caster is mostly
    // drawn into the pages of a few levels at once. Few casters get room for all levels, which a first frame draws
    static constexpr uint64 CasterLevels = 4;
    static constexpr uint64 FewCasterDraws = 4096;
    Plan.RunBins.SetNum(Draws.Num(), IndexNone);
    TArray<uint64> Asked;
    TArray<uint64> Wholes;
    uint64 Tasks = 0;
    uint64 ShadowTasks = 0;
    uint64 Singles = 0;
    for (int32 View = 0; View < ViewCount; ++View)
    {
        const bool bSecond = bSecondCamera && View == ViewCount - 1;
        const bool bShadows = View > 0 && !bSecond;
        const int32 First = View * Batches.Num();
        for (int32 Start = 0; Start < Batches.Num();)
        {
            const int32 End = LVulkanSceneDrawsLibrary::GetRunEnd(Batches, Start, bShadows);
            if (bShadows && !MInstanceScene::IsSolid(Batches[Start].Run))
            {
                // Culling adds no glass and no water to a shadow
                Start = End;
                continue;
            }
            uint64 Clusters = 0;
            uint64 Whole = 0;
            for (int32 Index = Start; Index < End; ++Index)
            {
                Draws[First + Index].Bin = static_cast<uint32>(Asked.Num());
                if (bShadows)
                {
                    // Whole meshes have room apart, so that clusters never leave one without a shadow
                    const uint64 Casters = static_cast<uint64>(Batches[Index].Count);
                    const uint64 EveryLevel = Casters * static_cast<uint64>(Pass.ShadowLevels);
                    Whole += LMathLibrary::Min(EveryLevel, LMathLibrary::Max(Casters * CasterLevels, FewCasterDraws));
                }
                if (HasClusters(Batches[Index]))
                {
                    const uint64 Count = static_cast<uint64>(Batches[Index].Count);
                    const uint32 Each = Batches[Index].Run.ClusterCount;
                    Clusters += Count * Batches[Index].Run.MostShown * (bShadows ? CasterLevels : 1);
                    Singles += bSecond ? 0 : Count * LMathLibrary::Min(Each, FewClusters);

                    // Every level of shadows tests a caster by itself
                    const uint64 Blocks = Count * ((Each + ClustersPerTask - 1) / ClustersPerTask);
                    Tasks += bSecond || bShadows ? 0 : Blocks;
                    ShadowTasks += bShadows ? Blocks * static_cast<uint64>(Pass.ShadowLevels) : 0;
                }
            }
            if (Clusters + Whole > 0)
            {
                Plan.RunBins[First + Start] = Asked.Num();
                Clusters = LMathLibrary::Min<uint64>(Clusters, Pass.Device->GetMaxIndirectDraws());
                Asked.Add(Clusters);
                Wholes.Add(Whole);
            }
            Start = End;
        }
    }

    // What did not fit was drawn whole, so there is room for it from now on. When there cannot be, those that used it last time come first
    FVulkanViewState& State = *Pass.State;
    TArray<uint64> Used;
    if (const TArray<FClusterBin> Last = ReadUsed(Pass, Asked.Num() + 1); !Last.IsEmpty())
    {
        for (int32 Index = 0; Index < Asked.Num(); ++Index)
        {
            Used.Add(Last[Index].Reserved);
        }
        const FClusterBin& Lack = Last[Asked.Num()];
        State.TaskRoom = LMathLibrary::Max(State.TaskRoom, LClusterRoomLibrary::AddSpare(Lack.Reserved));
        State.ShadowTaskRoom = LMathLibrary::Max(State.ShadowTaskRoom, LClusterRoomLibrary::AddSpare(Lack.Count));
    }
    GrowRoom(Pass, LClusterRoomLibrary::GetWanted(Asked, Used));
    const TArray<uint64> Shares = LClusterRoomLibrary::Share(Asked, Used, State.ClusterRoom);
    uint64 ShadowDraws = 0;
    for (int32 Index = 0; Index < Asked.Num(); ++Index)
    {
        FClusterBin Bin;
        Bin.First = Plan.DrawCapacity;
        Bin.Capacity =
            static_cast<uint32>(LMathLibrary::Min<uint64>(Shares[Index] + Wholes[Index], Pass.Device->GetMaxIndirectDraws()));
        ShadowDraws += Wholes[Index] > 0 ? Bin.Capacity : 0;
        Plan.DrawCapacity += Bin.Capacity;
        Plan.Bins.Add(Bin);
    }
    Plan.Bins.Emplace();
    Tasks = LMathLibrary::Min(Tasks, LMathLibrary::Clamp(State.TaskRoom, FirstTaskRoom, MostTasks));
    const uint64 Rest = FirstTaskRoom - LMathLibrary::Min(Tasks, FirstTaskRoom);
    Plan.ShadowTaskCapacity =
        static_cast<uint32>(LMathLibrary::Min(ShadowTasks, LMathLibrary::Clamp(State.ShadowTaskRoom, Rest, MostTasks)));
    Plan.TaskCapacity = static_cast<uint32>(Tasks) + Plan.ShadowTaskCapacity;

    // Few meshes need that many, and those past the half become tasks
    Plan.SingleCapacity = static_cast<uint32>(LMathLibrary::Min<uint64>(Singles / 2 + FewClusters, MostSingles));

    // Most casters lie in a page or two of a level, and a few large ones in all of them
    static constexpr uint64 LargeCasters = 1024 * 256;
    Plan.ShadowCapacity = Pass.ShadowLevels > 0 ? static_cast<uint32>(ShadowDraws * 2 + LargeCasters) : 0;
}

TArray<FClusterBin> LVulkanClustersLibrary::ReadUsed(FVulkanScenePass& Pass, int32 BinCount)
{
    TArray<FClusterBin> Bins;
    const FVulkanViewSlot& InFlight = Pass.GetSlot();
    if (InFlight.UsedBinCount == BinCount)
    {
        Pass.Device->InvalidateBuffer(*InFlight.UsedBins);
        Bins.SetNum(BinCount);
        std::memcpy(Bins.GetData(), InFlight.UsedBins->Mapped, static_cast<size_t>(BinCount) * sizeof(FClusterBin));
    }
    return Bins;
}

void LVulkanClustersLibrary::GrowRoom(FVulkanScenePass& Pass, uint64 Wanted)
{
    // Each has a draw and a place in the list of what is visible, and buffers grow by more than they need
    static constexpr uint64 BytesEach = 2 * (sizeof(FClusterDraw) + sizeof(FClusterPlace) + sizeof(uint32));
    uint64& Room = Pass.State->ClusterRoom;
    Room = LMathLibrary::Max(Room, FirstClusterRoom);
    if (Wanted > Room)
    {
        // The rest of the free memory is for textures and meshes that load later
        Room = LMathLibrary::Clamp(Wanted, Room, Room + Pass.Device->GetFreeMemory() / 4 / BytesEach);
    }
    Room = LMathLibrary::Min(Room, static_cast<uint64>(Pass.Scene->Settings.MostClusters));
}

void LVulkanClustersLibrary::CopyUsed(FVulkanScenePass& Pass)
{
    FVulkanViewSlot& InFlight = Pass.GetSlot();
    InFlight.UsedBinCount = 0;
    const int32 BinCount = Pass.Clusters.Bins.Num();
    if (BinCount == 0 || BinCount > MostUsedBins)
    {
        return;
    }
    if (!InFlight.UsedBins.IsValid())
    {
        TResult<TUniquePtr<FVulkanBuffer>> Made =
            Pass.Device->CreateReadBackBuffer(static_cast<uint64>(MostUsedBins) * sizeof(FClusterBin), "Used cluster bins");
        if (Made.IsError())
        {
            return;
        }
        InFlight.UsedBins = Made.StealValue();
    }
    const FGpuAccess Copied[] = {FGpuAccess(*InFlight.ClusterBins, EGpuUse::TransferRead),
        FGpuAccess(*InFlight.UsedBins, EGpuUse::TransferWrite)};
    LVulkanBarriersLibrary::Use(Pass.Commands, Pass.Frame, Copied);
    const VkBufferCopy Region = VkBufferCopy(0, 0, static_cast<uint64>(BinCount) * sizeof(FClusterBin));
    vkCmdCopyBuffer(Pass.Commands, InFlight.ClusterBins->Buffer, InFlight.UsedBins->Buffer, 1, &Region);
    LVulkanBarriersLibrary::Use(Pass.Commands, Pass.Frame, FGpuAccess(*InFlight.UsedBins, EGpuUse::HostRead));
    InFlight.UsedBinCount = BinCount;
}

VkDeviceAddress LVulkanClustersLibrary::Prepare(FVulkanScenePass& Pass)
{
    const FVulkanClusterPlan& Plan = Pass.Clusters;
    if (!Plan.HasBins())
    {
        return 0;
    }
    MVulkanDevice& Device = *Pass.Device;
    FVulkanViewState& State = *Pass.State;
    FVulkanViewSlot& InFlight = Pass.GetSlot();
    static constexpr VkBufferUsageFlags Storage = VK_BUFFER_USAGE_STORAGE_BUFFER_BIT;
    static constexpr VkBufferUsageFlags Indirect = Storage | VK_BUFFER_USAGE_INDIRECT_BUFFER_BIT;
    const uint64 Draws = Plan.DrawCapacity;
    const uint64 BinBytes = static_cast<uint64>(Plan.Bins.Num()) * sizeof(FClusterBin);
    Device.ReserveBuffer(State.ClusterTasks, (static_cast<uint64>(Plan.TaskCapacity) + 1) * sizeof(FClusterTask), Storage,
        false, "Cluster tasks");
    Device.ReserveBuffer(State.ClusterDispatch, sizeof(FClusterDispatch), Indirect, false, "Cluster dispatch");

    // A task of blocks stands for at least two tasks of clusters, so half as many always fit
    Device.ReserveBuffer(State.BlockTasks, (static_cast<uint64>(Plan.TaskCapacity) / 2 + 1) * sizeof(FClusterTask),
        Storage, false, "Cluster block tasks");
    Device.ReserveBuffer(State.BlockDispatch, sizeof(FClusterDispatch), Indirect, false, "Cluster block dispatch");
    Device.ReserveBuffer(State.SingleClusters, static_cast<uint64>(Plan.SingleCapacity) * sizeof(FSingleCluster),
        Storage, false, "Single clusters");
    Device.ReserveBuffer(State.SingleDispatch, sizeof(FClusterDispatch), Indirect, false, "Single cluster dispatch");
    Device.ReserveBuffer(State.ClusterDraws, Draws * sizeof(FClusterDraw), Indirect, false, "Cluster draws");
    Device.ReserveBuffer(State.ClusterPlaces, Draws * sizeof(FClusterPlace), Storage, false, "Cluster places");
    Device.ReserveBuffer(InFlight.ClusterBins, BinBytes, Indirect | VK_BUFFER_USAGE_TRANSFER_SRC_BIT, true, "Cluster bins");
    Device.ReserveBuffer(InFlight.ClusterWork, sizeof(FClusterWork), Storage, true, "Cluster work");
    if (Pass.ShadowLevels > 0)
    {
        Device.ReserveBuffer(State.ShadowInstances, static_cast<uint64>(Plan.ShadowCapacity) * sizeof(FShadowInstance),
            Storage, false, "Shadow casters");
    }
    if (IsShown(Pass))
    {
        Device.ReserveBuffer(State.ClusterShown, Draws * sizeof(uint32), Storage, false, "Shown clusters");
    }
    std::memcpy(InFlight.ClusterBins->Mapped, Plan.Bins.GetData(), BinBytes);
    Device.FlushBuffer(*InFlight.ClusterBins);

    FClusterWork Work;
    Work.Tasks = State.ClusterTasks->Address;
    Work.Dispatch = State.ClusterDispatch->Address;
    Work.BlockTasks = State.BlockTasks->Address;
    Work.BlockDispatch = State.BlockDispatch->Address;
    Work.Singles = State.SingleClusters->Address;
    Work.SingleDispatch = State.SingleDispatch->Address;
    Work.Bins = InFlight.ClusterBins->Address;
    Work.Draws = State.ClusterDraws->Address;
    Work.Places = State.ClusterPlaces->Address;
    Work.Shown = IsShown(Pass) ? State.ClusterShown->Address : 0;
    if (Pass.ShadowLevels > 0)
    {
        Work.ShadowInstances = State.ShadowInstances->Address;
        Work.ShadowInstanceCount = State.ShadowInstanceCount->Address;
        Work.ShadowCapacity = Plan.ShadowCapacity;
    }
    if (Pass.bTwoPasses && Plan.bClusters)
    {
        Work.LastSeen = State.SeenClusters[State.LastSeen]->Address;
        Work.Seen = State.SeenClusters[1 - State.LastSeen]->Address;
    }
    Work.TaskCapacity = Plan.TaskCapacity;
    Work.ShadowTaskCapacity = Plan.ShadowTaskCapacity;
    Work.LackBin = static_cast<uint32>(Plan.Bins.Num() - 1);
    Work.SingleCapacity = Plan.SingleCapacity;
    Work.FirstVisible = Plan.FirstVisible;
    Work.ShowCulled = Pass.Scene->View.Look.bCulledClusters ? 1u : 0u;
    const FDetailView Pixel = LVulkanCullingLibrary::GetDetailView(*Pass.Scene, 1.0f);
    Work.PixelBase = Pixel.Base;
    Work.PixelPerDistance = Pixel.PerDistance;
    std::memcpy(InFlight.ClusterWork->Mapped, &Work, sizeof(Work));
    Device.FlushBuffer(*InFlight.ClusterWork);
    return InFlight.ClusterWork->Address;
}

void LVulkanClustersLibrary::PrepareSeen(FVulkanScenePass& Pass, const MInstanceScene& Instances, bool bForget)
{
    if (!Pass.Clusters.bClusters)
    {
        return;
    }
    FVulkanViewState& State = *Pass.State;
    const uint64 Bytes = static_cast<uint64>(Instances.GetSeenWordCount()) * sizeof(uint32);
    const bool bRemadeFirst = Pass.Device->ReserveBuffer(
        State.SeenClusters[0], Bytes, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT, false, "Clusters seen last frame");
    const bool bRemadeSecond = Pass.Device->ReserveBuffer(
        State.SeenClusters[1], Bytes, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT, false, "Clusters seen this frame");
    FVulkanBuffer& Last = *State.SeenClusters[State.LastSeen];
    FVulkanBuffer& This = *State.SeenClusters[1 - State.LastSeen];
    const FGpuAccess Cleared[] = {FGpuAccess(This, EGpuUse::TransferWrite), FGpuAccess(Last, EGpuUse::TransferWrite)};
    const bool bFill = bForget || bRemadeFirst || bRemadeSecond;
    LVulkanBarriersLibrary::Use(Pass.Commands, Pass.Frame, TArrayView<const FGpuAccess>(Cleared, bFill ? 2 : 1));
    if (bFill)
    {
        vkCmdFillBuffer(Pass.Commands, Last.Buffer, 0, VK_WHOLE_SIZE, 0xFFFFFFFFu);
    }
    vkCmdFillBuffer(Pass.Commands, This.Buffer, 0, VK_WHOLE_SIZE, 0);
}

void LVulkanClustersLibrary::ResetTasks(FVulkanScenePass& Pass)
{
    if (!Pass.Clusters.HasBins())
    {
        return;
    }

    // The culling of whole meshes reserves room in the bins, and draws whole casters
    const FGpuAccess Binned[] = {FGpuAccess(*Pass.GetSlot().ClusterBins, EGpuUse::ShaderWrite),
        FGpuAccess(*Pass.State->ClusterDraws, EGpuUse::ShaderWrite),
        FGpuAccess(*Pass.State->ClusterPlaces, EGpuUse::ShaderWrite)};
    LVulkanBarriersLibrary::Use(Pass.Commands, Pass.Frame, Binned);
    if (!Pass.Clusters.bClusters)
    {
        return;
    }
    FVulkanViewState& State = *Pass.State;
    const FGpuAccess Emptied[] = {
        FGpuAccess(*State.ClusterDispatch, EGpuUse::TransferWrite),
        FGpuAccess(*State.BlockDispatch, EGpuUse::TransferWrite),
        FGpuAccess(*State.SingleDispatch, EGpuUse::TransferWrite),
    };
    LVulkanBarriersLibrary::Use(Pass.Commands, Pass.Frame, Emptied);
    const FClusterDispatch Empty;
    vkCmdUpdateBuffer(Pass.Commands, State.ClusterDispatch->Buffer, 0, sizeof(Empty), &Empty);
    vkCmdUpdateBuffer(Pass.Commands, State.BlockDispatch->Buffer, 0, sizeof(Empty), &Empty);
    vkCmdUpdateBuffer(Pass.Commands, State.SingleDispatch->Buffer, 0, sizeof(Empty), &Empty);
    const FGpuAccess Filled[] = {
        FGpuAccess(*State.ClusterDispatch, EGpuUse::ShaderWrite),
        FGpuAccess(*State.ClusterTasks, EGpuUse::ShaderWrite),
        FGpuAccess(*State.BlockDispatch, EGpuUse::ShaderWrite),
        FGpuAccess(*State.BlockTasks, EGpuUse::ShaderWrite),
        FGpuAccess(*State.SingleDispatch, EGpuUse::ShaderWrite),
        FGpuAccess(*State.SingleClusters, EGpuUse::ShaderWrite),
    };
    LVulkanBarriersLibrary::Use(Pass.Commands, Pass.Frame, Filled);
}

FClusterCullConstants LVulkanClustersLibrary::GetConstants(const FCullConstants& Cull)
{
    FClusterCullConstants Constants;
    Constants.Primitives = Cull.Primitives;
    Constants.Sections = Cull.Sections;
    Constants.Commands = Cull.Commands;
    Constants.Visible = Cull.Visible;
    Constants.Views = Cull.Views;
    Constants.Batches = Cull.Draws;
    Constants.Counts = Cull.Counts;
    Constants.Occlusion = Cull.Occlusion;
    Constants.Work = Cull.Clusters;
    Constants.Eye = Cull.Eye;
    Constants.Pass = Cull.Pass;
    Constants.BatchCount = Cull.BatchCount;
    Constants.Shadows = Cull.Shadows;
    Constants.Movements = Cull.Movements;
    return Constants;
}

void LVulkanClustersLibrary::RecordBlocks(FVulkanScenePass& Pass, const FCullConstants& Cull)
{
    // It writes the tasks of the cluster culling, whose own barrier waits for them
    FVulkanViewState& State = *Pass.State;
    FGpuAccess Accesses[13] = {
        FGpuAccess(*State.BlockTasks, EGpuUse::ShaderRead),
        FGpuAccess(*State.BlockDispatch, EGpuUse::IndirectRead),
        FGpuAccess(*State.ClusterTasks, EGpuUse::ShaderWrite),
        FGpuAccess(*State.ClusterDispatch, EGpuUse::ShaderWrite),
        FGpuAccess(*Pass.Gpu->Primitives, EGpuUse::ShaderRead),
        FGpuAccess(*Pass.Gpu->Sections, EGpuUse::ShaderRead),
    };
    int32 Count = 6;
    if (State.VisibleCounter.IsValid())
    {
        Accesses[Count++] = FGpuAccess(*State.VisibleCounter, EGpuUse::ShaderWrite);
    }
    LVulkanShadowsLibrary::AddCullAccesses(Pass, Accesses, Count);
    if (Cull.Pass == 1)
    {
        Accesses[Count++] = FGpuAccess(*State.SeenClusters[State.LastSeen], EGpuUse::ShaderRead);
    }
    if (Cull.Pass == 2)
    {
        Accesses[Count++] = FGpuAccess(*State.Pyramid, EGpuUse::ShaderRead);
    }
    LVulkanBarriersLibrary::Use(Pass.Commands, Pass.Frame, TArrayView<const FGpuAccess>(Accesses, Count));
    Pass.Bind(EScenePipeline::BlockCull);
    Pass.Pipelines->PushConstants(Pass.Commands, GetConstants(Cull));
    vkCmdDispatchIndirect(Pass.Commands, State.BlockDispatch->Buffer, 0);
}

void LVulkanClustersLibrary::Record(FVulkanScenePass& Pass, const FCullConstants& Cull)
{
    if (!Pass.Clusters.bClusters)
    {
        return;
    }
    FVulkanViewState& State = *Pass.State;
    FVulkanViewSlot& InFlight = Pass.GetSlot();
    const MGpuZone Zone(*Pass.Frames, Pass.Commands, "GPU.Culling.Clusters");
    RecordBlocks(Pass, Cull);

    // The shaders read the dispatches too, which the barriers of the tasks and single clusters cover
    FGpuAccess Accesses[21] = {
        FGpuAccess(*State.SingleClusters, EGpuUse::ShaderRead),
        FGpuAccess(*State.SingleDispatch, EGpuUse::IndirectRead),
        FGpuAccess(*State.ClusterTasks, EGpuUse::ShaderRead),
        FGpuAccess(*State.ClusterDispatch, EGpuUse::IndirectRead),
        FGpuAccess(*State.ClusterDraws, EGpuUse::ShaderWrite),
        FGpuAccess(*State.ClusterPlaces, EGpuUse::ShaderWrite),
        FGpuAccess(*InFlight.ClusterBins, EGpuUse::ShaderWrite),
        FGpuAccess(*InFlight.Visible, EGpuUse::ShaderWrite),
        FGpuAccess(*InFlight.DrawCommands, EGpuUse::ShaderRead),
        FGpuAccess(*Pass.Gpu->Primitives, EGpuUse::ShaderRead),
        FGpuAccess(*Pass.Gpu->Sections, EGpuUse::ShaderRead),
    };
    int32 Count = 11;
    if (State.VisibleCounter.IsValid())
    {
        Accesses[Count++] = FGpuAccess(*State.VisibleCounter, EGpuUse::ShaderWrite);
    }
    LVulkanShadowsLibrary::AddCullAccesses(Pass, Accesses, Count);
    if (Cull.Pass != 0)
    {
        Accesses[Count++] = FGpuAccess(*State.SeenClusters[State.LastSeen], EGpuUse::ShaderRead);
        Accesses[Count++] = FGpuAccess(*State.Seen[State.LastSeen], EGpuUse::ShaderRead);
    }
    if (Cull.Pass == 2)
    {
        Accesses[Count++] = FGpuAccess(*State.SeenClusters[1 - State.LastSeen], EGpuUse::ShaderWrite);
        Accesses[Count++] = FGpuAccess(*State.Pyramid, EGpuUse::ShaderRead);
    }
    if (IsShown(Pass))
    {
        Accesses[Count++] = FGpuAccess(*State.ClusterShown, EGpuUse::ShaderWrite);
    }
    LVulkanBarriersLibrary::Use(Pass.Commands, Pass.Frame, TArrayView<const FGpuAccess>(Accesses, Count));

    const FClusterCullConstants Constants = GetConstants(Cull);
    Pass.Bind(EScenePipeline::ClusterCull);
    Pass.Pipelines->PushConstants(Pass.Commands, Constants);
    vkCmdDispatchIndirect(Pass.Commands, State.ClusterDispatch->Buffer, 0);

    // Both add to the same bins at different places, so neither waits for the other
    Pass.Bind(EScenePipeline::SingleCull);
    Pass.Pipelines->PushConstants(Pass.Commands, Constants);
    vkCmdDispatchIndirect(Pass.Commands, State.SingleDispatch->Buffer, 0);
}

void LVulkanClustersLibrary::AddAccesses(const FVulkanScenePass& Pass, TArrayView<FGpuAccess> Accesses, int32& Count)
{
    if (!Pass.Clusters.HasBins())
    {
        return;
    }
    Accesses[Count++] = FGpuAccess(*Pass.State->ClusterDraws, EGpuUse::IndirectRead);
    Accesses[Count++] = FGpuAccess(*Pass.State->ClusterPlaces, EGpuUse::ShaderRead);
    Accesses[Count++] = FGpuAccess(*Pass.GetSlot().ClusterBins, EGpuUse::IndirectRead);
    if (IsShown(Pass))
    {
        Accesses[Count++] = FGpuAccess(*Pass.State->ClusterShown, EGpuUse::ShaderRead);
    }
}

void LVulkanClustersLibrary::Draw(FVulkanScenePass& Pass, int32 Command)
{
    const FVulkanClusterPlan& Plan = Pass.Clusters;
    if (!Plan.HasBins() || Plan.RunBins[Command] == IndexNone)
    {
        return;
    }
    const int32 Index = Plan.RunBins[Command];
    const FClusterBin& Bin = Plan.Bins[Index];
    const VkDeviceSize Counts = static_cast<VkDeviceSize>(Index) * sizeof(FClusterBin) + offsetof(FClusterBin, Count);
    vkCmdDrawIndexedIndirectCount(Pass.Commands, Pass.State->ClusterDraws->Buffer,
        static_cast<VkDeviceSize>(Bin.First) * sizeof(FClusterDraw), Pass.GetSlot().ClusterBins->Buffer, Counts,
        Bin.Capacity, sizeof(FClusterDraw));
    Pass.Frames->CountDraws(1);
}
