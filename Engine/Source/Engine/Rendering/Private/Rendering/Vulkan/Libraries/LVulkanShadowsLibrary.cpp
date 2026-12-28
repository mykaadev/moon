#include "Rendering/Vulkan/Libraries/LVulkanShadowsLibrary.h"

#include "Rendering/Libraries/LShadowPagesLibrary.h"
#include "Rendering/Types/FCameraView.h"
#include "Rendering/Types/FDrawList.h"
#include "Rendering/Vulkan/Libraries/LVulkanClustersLibrary.h"
#include "Rendering/Vulkan/Libraries/LVulkanCullingLibrary.h"
#include "Rendering/Vulkan/Libraries/LVulkanPipelinesLibrary.h"
#include "Rendering/Vulkan/Libraries/LVulkanSceneDrawsLibrary.h"
#include "Rendering/Vulkan/Objects/MGpuZone.h"
#include "Rendering/Vulkan/Objects/MVulkanAssetStore.h"
#include "Rendering/Vulkan/Objects/MVulkanDevice.h"
#include "Rendering/Vulkan/Objects/MVulkanFrames.h"

#include <cstddef>
#include <cstring>

// A sun that turned twice within this many seconds is followed exactly, and all pages are drawn each frame
static constexpr float SteadySunSeconds = 1.0f;

// Why a block of pages asks for a tile, in the order that they get them, as ShadowPages.slang has it
static constexpr uint32 BlockMoved = 1u << 31;
static constexpr uint32 BlockWaited = 1u << 30;
static constexpr uint32 BlockSways = 1u << 29;

FVulkanShadowFrame LVulkanShadowsLibrary::Plan(FVulkanScenePass& Pass, const MInstanceScene& Instances)
{
    const FDrawScene& Scene = *Pass.Scene;
    const FSceneView& View = Scene.View;
    FVulkanViewState& State = *Pass.State;
    FVulkanShadowFrame Shadows;
    Shadows.Sun = UpdateSun(Pass);
    Shadows.bDrawn = View.bSunShadows && View.Shadows.Distance > 0.0f && Instances.GetCasterCount() > 0;
    if (!Shadows.bDrawn)
    {
        State.ShadowKey.Reset();
        ReleaseUnused(Pass);
        return Shadows;
    }
    State.ShadowFrame = Pass.Frame;
    Shadows.LevelCount = LShadowPagesLibrary::GetLevelCount(View.Shadows.Distance);
    Shadows.PageCount = LShadowPagesLibrary::GetPageCount(Pass.Size.width, Pass.Size.height);
    Shadows.CasterTexels = GetCasterTexels(Scene);
    FVulkanShadowKey Now;
    Now.Scene = Instances.GetSerial();
    Now.Changes = Instances.GetChangeSerial();
    Now.Sun = Shadows.Sun;
    Now.Distance = View.Shadows.Distance;
    Now.LevelCount = Shadows.LevelCount;
    Now.PageCount = Shadows.PageCount;
    Now.CasterTexels = Shadows.CasterTexels;
    const LShadowPagesLibrary::FAxes Axes = LShadowPagesLibrary::GetAxes(Shadows.Sun);
    for (int32 Level = 0; Level < Shadows.LevelCount; ++Level)
    {
        Now.Levels[Level] = LShadowPagesLibrary::GetLevel(Axes, View.Eye, Level);
    }

    // What the camera saw stays true under another light; the pages themselves do not
    const bool bNew = Reserve(Pass, Shadows);
    const bool bKept = !bNew && State.ShadowKey.IsSet();
    const FVulkanShadowKey Last = bKept ? State.ShadowKey.GetValue() : Now;
    Shadows.bForgetAll = !bKept || Last.LevelCount != Now.LevelCount || Last.PageCount != Now.PageCount;
    Shadows.bTurned = !(Last.Sun == Now.Sun);
    const bool bSameCasters = Last.Scene == Now.Scene && (Last.Changes == Now.Changes || Last.Changes + 1 == Now.Changes);
    const bool bSameMap = !Shadows.bTurned && Last.Distance == Now.Distance && Last.CasterTexels == Now.CasterTexels;
    const bool bSameWind = State.LastWind.IsSet() == Pass.LastWind.IsSet() || Instances.GetSwayKinds().IsEmpty();
    Shadows.bForgetPages = Shadows.bForgetAll || !Scene.bShadowCache || !bSameCasters || !bSameMap || !bSameWind;

    // The casters that changed, whose pages are drawn again. The GPU finds those that the wind moves
    Shadows.bSways = !Shadows.bForgetPages && Pass.SwayForces != 0 && !(State.LastWind == Pass.LastWind);
    if (!Shadows.bForgetPages)
    {
        TArray<MInstanceScene::FChangedCaster> Changed;
        if (Last.Changes != Now.Changes)
        {
            const TArrayView<const MInstanceScene::FChangedCaster> Casters = Instances.GetChangedCasters();
            Changed.Append(Casters.GetData(), Casters.Num());
        }
        Shadows.ChangedCount = Changed.Num();
        if (Changed.Num() > 0)
        {
            const uint64 Bytes = static_cast<uint64>(Changed.Num()) * sizeof(MInstanceScene::FChangedCaster);
            TUniquePtr<FVulkanBuffer>& Buffer = Pass.GetSlot().ChangedCasters;
            Pass.Device->ReserveBuffer(Buffer, Bytes, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT, true, "Changed casters");
            std::memcpy(Buffer->Mapped, Changed.GetData(), Bytes);
            Pass.Device->FlushBuffer(*Buffer);
        }
    }
    WritePages(Pass, Shadows, Now, Last);
    Shadows.Pages = Pass.GetSlot().ShadowPages->Address;
    State.ShadowKey = Now;
    return Shadows;
}

FDetailView LVulkanShadowsLibrary::GetTexelView(const FDrawScene& Scene)
{
    // Texels come out from half a pixel to a whole one wide, as the filter spreads over a few of them
    return LVulkanCullingLibrary::GetDetailView(Scene, 1.0f / LMathLibrary::Max(Scene.View.Shadows.Sharpness, 0.01f));
}

float LVulkanShadowsLibrary::GetCasterTexels(const FDrawScene& Scene)
{
    // Two texels, which the biases cover
    const FShadowSettings& Shadows = Scene.View.Shadows;
    return Scene.DetailError > 0.0f ? LMathLibrary::Min(2.0f, Shadows.DepthBias + Shadows.NormalBias) : 0.0f;
}

FVector LVulkanShadowsLibrary::UpdateSun(FVulkanScenePass& Pass)
{
    FVulkanViewState& State = *Pass.State;
    const FVector Step = LShadowPagesLibrary::GetSunDirection(Pass.Scene->View, true);
    State.SinceSunStep += Pass.Scene->DeltaTime;
    if (!(Step == State.SunStep))
    {
        State.BetweenSunSteps = State.SinceSunStep;
        State.SinceSunStep = 0.0f;
        State.SunStep = Step;
    }
    const bool bSteady = State.BetweenSunSteps > SteadySunSeconds || State.SinceSunStep > SteadySunSeconds;
    return Pass.Scene->bShadowCache && bSteady ? Step : LShadowPagesLibrary::GetSunDirection(Pass.Scene->View, false);
}

LVulkanShadowsLibrary::FLayout LVulkanShadowsLibrary::GetLayout(int32 LevelCount, int32 PageCount)
{
    const uint64 Places = static_cast<uint64>(LevelCount) * static_cast<uint64>(LShadowPagesLibrary::PagesPerLevel);
    const uint64 Pages = static_cast<uint64>(PageCount);
    FLayout Layout;
    Layout.Table = Layout.Marks + Places * sizeof(uint32);
    Layout.Pages = Layout.Table + Places * sizeof(uint32);
    Layout.State = Layout.Pages + Pages * sizeof(FShadowPageRecord);
    Layout.Rows = Layout.State + sizeof(FShadowPageState);
    Layout.ChangedRows = Layout.Rows + static_cast<uint64>(LevelCount * LShadowPagesLibrary::PagesAcross) * sizeof(uint64);
    Layout.SwayingRows = Layout.ChangedRows + (Layout.ChangedRows - Layout.Rows);
    Layout.WaitingRows = Layout.SwayingRows + (Layout.ChangedRows - Layout.Rows);
    Layout.Counts = Layout.WaitingRows + (Layout.ChangedRows - Layout.Rows);
    Layout.Blocks = Layout.Counts + sizeof(FShadowPageCounts);
    Layout.Asking = Layout.Blocks + static_cast<uint64>(LevelCount * LShadowPagesLibrary::BlocksPerLevel) * sizeof(uint32);
    Layout.Offered = Layout.Asking + Places * sizeof(uint32);
    Layout.Drawn = Layout.Offered + Pages * sizeof(uint32);
    Layout.End = Layout.Drawn + Pages * sizeof(uint32);
    return Layout;
}

bool LVulkanShadowsLibrary::Reserve(FVulkanScenePass& Pass, const FVulkanShadowFrame& Shadows)
{
    MVulkanDevice& Device = *Pass.Device;
    FVulkanViewState& State = *Pass.State;
    const VkExtent2D Pool = VkExtent2D(static_cast<uint32>(LShadowPagesLibrary::PoolAcross * LShadowPagesLibrary::PageTexels),
        static_cast<uint32>(Shadows.PageCount / LShadowPagesLibrary::PoolAcross * LShadowPagesLibrary::PageTexels));
    bool bNew = false;
    if (!State.ShadowMap.IsValid() || State.ShadowMap->Extent.height != Pool.height)
    {
        Device.ReleaseLater(MoveTemp(State.ShadowMap));
        State.ShadowMap = Device.MakeTarget(Pool, MVulkanScenePipelines::DepthFormat, "Shadow pages");
        bNew = true;
    }
    TUniquePtr<FVulkanImage>& Tiles = Pass.Images->ShadowTiles;
    if (!Tiles.IsValid())
    {
        // Views of one size keep as many pages, so they share the tiles
        static constexpr int32 Side = LShadowPagesLibrary::TileTexels;
        const int32 Rows = LShadowPagesLibrary::GetTileCount(Shadows.PageCount) / LShadowPagesLibrary::TilesAcross;
        Tiles = Device.MakeTarget(
            VkExtent2D(static_cast<uint32>(LShadowPagesLibrary::TilesAcross * Side), static_cast<uint32>(Rows * Side)),
            MVulkanScenePipelines::DepthFormat, "Shadow tiles");
    }
    static constexpr VkBufferUsageFlags Storage = VK_BUFFER_USAGE_STORAGE_BUFFER_BIT;
    const uint64 Bytes = GetLayout(Shadows.LevelCount, Shadows.PageCount).End;
    bNew |= Device.ReserveBuffer(State.ShadowMemory, Bytes, Storage, false, "Shadow page table");
    bNew |= Device.ReserveBuffer(State.ShadowArgs, sizeof(FShadowArgs), Storage | VK_BUFFER_USAGE_INDIRECT_BUFFER_BIT,
        false, "Shadow page draws");
    bNew |= Device.ReserveBuffer(
        State.ShadowInstanceCount, sizeof(FShadowInstanceCount), Storage, false, "Shadow caster count");
    Device.ReserveBuffer(
        Pass.GetSlot().ShadowPages, sizeof(FShadowPageConstants), Storage, true, "Shadow page layout");
    return bNew;
}

void LVulkanShadowsLibrary::ReleaseUnused(FVulkanScenePass& Pass)
{
    FVulkanViewState& State = *Pass.State;
    if (!State.ShadowMap.IsValid() || State.ShadowFrame + UnusedSceneFrames >= Pass.Frame)
    {
        return;
    }
    Pass.Device->ReleaseLater(MoveTemp(State.ShadowMap));
    Pass.Device->ReleaseLater(MoveTemp(State.ShadowMemory));
    Pass.Device->ReleaseLater(MoveTemp(State.ShadowInstances));
}

void LVulkanShadowsLibrary::WritePages(FVulkanScenePass& Pass, const FVulkanShadowFrame& Shadows, const FVulkanShadowKey& Now,
    const FVulkanShadowKey& Last)
{
    const FSceneView& View = Pass.Scene->View;
    const FVulkanViewState& State = *Pass.State;
    const LShadowPagesLibrary::FAxes Axes = LShadowPagesLibrary::GetAxes(Shadows.Sun);
    const LShadowPagesLibrary::FDepthCell Depth = LShadowPagesLibrary::GetDepthCell(Axes, View.Eye, View.Shadows.Distance);
    const VkExtent2D Pool = State.ShadowMap->Extent;
    const FVulkanImage& Tiles = *Pass.Images->ShadowTiles;
    const FDetailView Detail = GetTexelView(*Pass.Scene);
    const FLayout Layout = GetLayout(Shadows.LevelCount, Shadows.PageCount);
    const VkDeviceAddress Memory = State.ShadowMemory->Address;
    FShadowPageConstants Pages;
    Pages.Right = Axes.Right;
    Pages.LevelCount = static_cast<uint32>(Shadows.LevelCount);
    Pages.Down = Axes.Down;
    Pages.PageCount = static_cast<uint32>(Shadows.PageCount);
    Pages.Along = Axes.Along;
    Pages.Map = State.ShadowMap->TextureIndex;
    Pages.PoolTexel = FVector2(1.0f / static_cast<float>(Pool.width), 1.0f / static_cast<float>(Pool.height));
    Pages.DepthPerCentimeter = Depth.DepthPerCentimeter;
    Pages.DepthCell = Depth.Cell;
    Pages.DepthCellSize = Depth.Size;
    Pages.EyeDepth = Depth.EyeDepth;
    Pages.Tiles = Tiles.TextureIndex;
    Pages.TileCount = static_cast<uint32>(LShadowPagesLibrary::GetTileCount(Shadows.PageCount));
    Pages.TilesTexel =
        FVector2(1.0f / static_cast<float>(Tiles.Extent.width), 1.0f / static_cast<float>(Tiles.Extent.height));
    Pages.DetailBase = Detail.Base;
    Pages.DetailPerDistance = Detail.PerDistance;
    Pages.Table = Memory + Layout.Table;
    Pages.Marks = Memory + Layout.Marks;
    Pages.Pages = Memory + Layout.Pages;
    Pages.Rows = Memory + Layout.Rows;
    Pages.ChangedRows = Memory + Layout.ChangedRows;
    Pages.SwayingRows = Memory + Layout.SwayingRows;
    Pages.WaitingRows = Memory + Layout.WaitingRows;
    Pages.Blocks = Memory + Layout.Blocks;
    Pages.Asking = Memory + Layout.Asking;
    Pages.Offered = Memory + Layout.Offered;
    Pages.Drawn = Memory + Layout.Drawn;
    Pages.Counts = Memory + Layout.Counts;
    Pages.State = Memory + Layout.State;
    Pages.InstanceCount = State.ShadowInstanceCount->Address;
    for (int32 Index = 0; Index < Shadows.LevelCount; ++Index)
    {
        const FShadowPageLevel& Level = Now.Levels[Index];
        const FShadowPageLevel& Before = Last.LevelCount == Now.LevelCount ? Last.Levels[Index] : Level;
        FShadowLevelConstants& Written = Pages.Levels[Index];
        Written.EyePlace = Level.EyePlace;
        Written.LastEyePlace = Before.EyePlace;
        Written.EyePage[0] = Level.EyeColumn;
        Written.EyePage[1] = Level.EyeRow;
        Written.LastEyePage[0] = Before.EyeColumn;
        Written.LastEyePage[1] = Before.EyeRow;
        Written.TexelSize = Level.TexelSize;
        Written.PageSize = Level.PageSize;
    }
    FVulkanBuffer& Buffer = *Pass.GetSlot().ShadowPages;
    std::memcpy(Buffer.Mapped, &Pages, sizeof(Pages));
    Pass.Device->FlushBuffer(Buffer);
}

void LVulkanShadowsLibrary::Empty(FVulkanScenePass& Pass, uint64 Start, uint64 End)
{
    vkCmdFillBuffer(Pass.Commands, Pass.State->ShadowMemory->Buffer, Start, End - Start, 0);
}

void LVulkanShadowsLibrary::Forget(FVulkanScenePass& Pass, const FVulkanShadowFrame& Shadows)
{
    // Each part follows the one before it, so what is emptied together is one fill
    const FVulkanViewState& State = *Pass.State;
    const FLayout Layout = GetLayout(Shadows.LevelCount, Shadows.PageCount);
    const FGpuAccess Emptied[] = {FGpuAccess(*State.ShadowMemory, EGpuUse::TransferWrite),
        FGpuAccess(*State.ShadowInstanceCount, EGpuUse::TransferWrite)};
    LVulkanBarriersLibrary::Use(Pass.Commands, Pass.Frame, TArrayView<const FGpuAccess>(Emptied, Shadows.bForgetPages ? 2 : 1));
    if (Shadows.bForgetPages)
    {
        // Pages that are all drawn again are not unfinished
        vkCmdFillBuffer(Pass.Commands, State.ShadowInstanceCount->Buffer, 0, VK_WHOLE_SIZE, 0);
    }
    if (Shadows.bForgetAll)
    {
        Empty(Pass, 0, Layout.Asking);
        return;
    }
    if (Shadows.bForgetPages)
    {
        Empty(Pass, Layout.Table, Layout.State);
    }
    Empty(Pass, Layout.Rows, Layout.Asking);
}

void LVulkanShadowsLibrary::RecordPages(FVulkanScenePass& Pass, const FVulkanShadowFrame& Shadows)
{
    if (!Shadows.bDrawn)
    {
        return;
    }
    const VkCommandBuffer Commands = Pass.Commands;
    const FVulkanViewState& State = *Pass.State;
    const MGpuZone Zone(*Pass.Frames, Commands, "GPU.Shadows.Pages");
    Forget(Pass, Shadows);
    FShadowUpdateConstants Update;
    Update.Pages = Shadows.Pages;
    Update.Args = State.ShadowArgs->Address;
    Update.Changed = Shadows.ChangedCount > 0 ? Pass.GetSlot().ChangedCasters->Address : 0;
    Update.ChangedCount = static_cast<uint32>(Shadows.ChangedCount);
    Update.Primitives = Pass.Gpu->Primitives->Address;
    Update.Frame = static_cast<uint32>(Pass.Frame);
    Update.SectionCount = static_cast<uint32>(Pass.SectionCount);
    Update.Eye = Pass.Scene->View.Eye;
    Update.Turned = Shadows.bTurned ? 1u : 0u;
    Update.Totals = State.VisibleCounter.IsValid() ? State.VisibleCounter->Address : 0;

    // Each step waits for the one before it
    const auto Wait = [&Pass, &State](EGpuUse Args)
    {
        FGpuAccess Used[4] = {
            FGpuAccess(*State.ShadowMemory, EGpuUse::ShaderWrite),
            FGpuAccess(*State.ShadowArgs, Args),
            FGpuAccess(*State.ShadowInstanceCount, EGpuUse::ShaderRead),
        };
        int32 Count = 3;
        if (State.VisibleCounter.IsValid())
        {
            Used[Count++] = FGpuAccess(*State.VisibleCounter, EGpuUse::ShaderWrite);
        }
        LVulkanBarriersLibrary::Use(Pass.Commands, Pass.Frame, TArrayView<const FGpuAccess>(Used, Count));
    };
    const uint32 PageGroups = (static_cast<uint32>(Shadows.PageCount) + 63) / 64;
    const uint32 Levels = static_cast<uint32>(Shadows.LevelCount);
    if (Shadows.ChangedCount > 0)
    {
        Wait(EGpuUse::ShaderWrite);
        LVulkanSceneDrawsLibrary::Dispatch(
            Pass, EScenePipeline::ShadowChange, Update, VkExtent2D((Update.ChangedCount + 63) / 64, Levels));
    }
    if (Shadows.bSways)
    {
        Wait(EGpuUse::ShaderWrite);
        FShadowUpdateConstants Sway = Update;
        Sway.Moves = State.SwayMoves->Address;
        Sway.ChangedCount = static_cast<uint32>(Pass.PrimitiveCount);
        LVulkanSceneDrawsLibrary::Dispatch(Pass, EScenePipeline::ShadowSway, Sway, VkExtent2D((Sway.ChangedCount + 63) / 64, 1));
    }
    Wait(EGpuUse::ShaderWrite);
    LVulkanSceneDrawsLibrary::Dispatch(Pass, EScenePipeline::ShadowKeep, Update, VkExtent2D(PageGroups, 1));
    Wait(EGpuUse::ShaderWrite);
    LVulkanSceneDrawsLibrary::Dispatch(Pass, EScenePipeline::ShadowAsk, Update,
        VkExtent2D(Levels * static_cast<uint32>(LShadowPagesLibrary::PagesPerLevel) / 64, 1));
    Wait(EGpuUse::ShaderWrite);
    LVulkanSceneDrawsLibrary::Dispatch(Pass, EScenePipeline::ShadowPlan, Update);
    Wait(EGpuUse::IndirectRead);
    LVulkanSceneDrawsLibrary::Dispatch(Pass, EScenePipeline::ShadowOffer, Update, VkExtent2D(PageGroups, 1));
    Wait(EGpuUse::IndirectRead);
    Pass.Bind(EScenePipeline::ShadowGive);
    Pass.Pipelines->PushConstants(Commands, Update);
    vkCmdDispatchIndirect(Commands, State.ShadowArgs->Buffer, offsetof(FShadowArgs, GiveGroups));
    const uint32 BlockGroups = (Levels * static_cast<uint32>(LShadowPagesLibrary::BlocksPerLevel) + 63) / 64;
    for (const uint32 Asking : {BlockMoved, BlockWaited, BlockSways})
    {
        Update.Asking = Asking;
        Wait(EGpuUse::IndirectRead);
        LVulkanSceneDrawsLibrary::Dispatch(Pass, EScenePipeline::ShadowTile, Update, VkExtent2D(BlockGroups, 1));
    }
    Wait(EGpuUse::IndirectRead);
    LVulkanSceneDrawsLibrary::Dispatch(Pass, EScenePipeline::ShadowSettle, Update, VkExtent2D(PageGroups, 1));

    // This frame's casters are counted from zero
    LVulkanBarriersLibrary::Use(Commands, Pass.Frame, FGpuAccess(*State.ShadowInstanceCount, EGpuUse::TransferWrite));
    vkCmdFillBuffer(Commands, State.ShadowInstanceCount->Buffer, 0, VK_WHOLE_SIZE, 0);
}

void LVulkanShadowsLibrary::AddCullAccesses(const FVulkanScenePass& Pass, TArrayView<FGpuAccess> Accesses, int32& Count)
{
    if (Pass.ShadowLevels == 0)
    {
        return;
    }
    const FVulkanViewState& State = *Pass.State;
    Accesses[Count++] = FGpuAccess(*State.ShadowMemory, EGpuUse::ShaderRead);
    Accesses[Count++] = FGpuAccess(*State.ShadowArgs, EGpuUse::IndirectRead);
    Accesses[Count++] = FGpuAccess(*State.ShadowInstances, EGpuUse::ShaderWrite);
    Accesses[Count++] = FGpuAccess(*State.ShadowInstanceCount, EGpuUse::ShaderWrite);
}

void LVulkanShadowsLibrary::Cull(FVulkanScenePass& Pass, const FCullConstants& Cull)
{
    if (Pass.ShadowLevels == 0)
    {
        return;
    }
    Pass.Bind(EScenePipeline::ShadowCull);
    Pass.Pipelines->PushConstants(Pass.Commands, Cull);
    vkCmdDispatchIndirect(Pass.Commands, Pass.State->ShadowArgs->Buffer, offsetof(FShadowArgs, CullGroups));
}

void LVulkanShadowsLibrary::Record(FVulkanScenePass& Pass, const FVulkanShadowFrame& Shadows)
{
    if (!Shadows.bDrawn)
    {
        return;
    }
    const VkCommandBuffer Commands = Pass.Commands;
    const FVulkanViewState& State = *Pass.State;
    FVulkanImage& Tiles = *Pass.Images->ShadowTiles;
    const MGpuZone Zone(*Pass.Frames, Commands, "GPU.Shadows");
    FGpuAccess Drawn[9] = {
        FGpuAccess(Tiles, EGpuUse::DepthTarget),
        FGpuAccess(*State.ShadowMemory, EGpuUse::ShaderRead),
        FGpuAccess(*State.ShadowArgs, EGpuUse::IndirectRead),
        FGpuAccess(*State.ShadowInstances, EGpuUse::ShaderRead),
        FGpuAccess(*Pass.Gpu->Primitives, EGpuUse::ShaderRead),
        FGpuAccess(*Pass.Gpu->Sections, EGpuUse::ShaderRead),
    };
    int32 DrawnCount = 6;
    LVulkanClustersLibrary::AddAccesses(Pass, Drawn, DrawnCount);
    LVulkanBarriersLibrary::Use(Commands, Pass.Frame, TArrayView<const FGpuAccess>(Drawn, DrawnCount));
    LVulkanPipelinesLibrary::BeginRendering(
        Commands, VkRect2D(VkOffset2D(0, 0), Tiles.Extent), VK_NULL_HANDLE, Tiles.View, VK_ATTACHMENT_LOAD_OP_CLEAR);
    LVulkanPipelinesLibrary::SetFullViewport(Commands, Tiles.Extent);
    FShadowConstants Constants;
    Constants.Eye = Pass.Scene->View.Eye;
    Constants.Time = Pass.Scene->View.Time;
    Constants.Primitives = Pass.Gpu->Primitives->Address;
    Constants.Sections = Pass.Gpu->Sections->Address;
    Constants.Instances = State.ShadowInstances->Address;
    Constants.Materials = Pass.Meshes->GetMaterialBuffer().Address;
    Constants.Pages = Shadows.Pages;
    Constants.Wind = Pass.Wind;

    // The casters' draws follow the camera's
    Pass.Pipelines->PushConstants(Commands, Constants);
    LVulkanSceneDrawsLibrary::DrawBatches(Pass, Pass.Batches.Num(), EScenePipeline::Shadow);
    vkCmdEndRendering(Commands);

    const MGpuZone CopyZone(*Pass.Frames, Commands, "GPU.Shadows.Copy");
    // The pages drawn are copied over what they held, and the others stay as they are
    FVulkanImage& Map = *State.ShadowMap;
    const FGpuAccess Copied[] = {FGpuAccess(Map, EGpuUse::DepthTarget), FGpuAccess(Tiles, EGpuUse::ShaderRead)};
    LVulkanBarriersLibrary::Use(Commands, Pass.Frame, Copied);
    LVulkanPipelinesLibrary::BeginRendering(
        Commands, VkRect2D(VkOffset2D(0, 0), Map.Extent), VK_NULL_HANDLE, Map.View, VK_ATTACHMENT_LOAD_OP_LOAD);
    LVulkanPipelinesLibrary::SetFullViewport(Commands, Map.Extent);
    Pass.Bind(EScenePipeline::ShadowCopy);
    Pass.Pipelines->PushConstants(Commands, Constants);
    vkCmdDrawIndirect(Commands, State.ShadowArgs->Buffer, offsetof(FShadowArgs, CopyCorners), 1, sizeof(FShadowArgs));
    Pass.Frames->CountDraws(1);
    vkCmdEndRendering(Commands);
}

void LVulkanShadowsLibrary::AddReadAccesses(const FVulkanScenePass& Pass, TArrayView<FGpuAccess> Accesses, int32& Count)
{
    if (Pass.ShadowLevels == 0)
    {
        return;
    }
    Accesses[Count++] = FGpuAccess(*Pass.State->ShadowMap, EGpuUse::ShaderRead);
    Accesses[Count++] = FGpuAccess(*Pass.State->ShadowMemory, EGpuUse::ShaderRead);
}

void LVulkanShadowsLibrary::Mark(FVulkanScenePass& Pass, const FVulkanShadowFrame& Shadows, bool bMore)
{
    if (!Shadows.bDrawn)
    {
        return;
    }
    const VkCommandBuffer Commands = Pass.Commands;
    FVulkanBuffer& Memory = *Pass.State->ShadowMemory;
    const MGpuZone Zone(*Pass.Frames, Commands, "GPU.Shadows.Mark");
    if (!bMore)
    {
        LVulkanBarriersLibrary::Use(Commands, Pass.Frame, FGpuAccess(Memory, EGpuUse::TransferWrite));
        Empty(Pass, 0, GetLayout(Shadows.LevelCount, Shadows.PageCount).Table);
    }
    const FGpuAccess Marked[] = {
        FGpuAccess(Memory, EGpuUse::ShaderWrite), FGpuAccess(*Pass.Images->Depth, EGpuUse::ShaderRead)};
    LVulkanBarriersLibrary::Use(Commands, Pass.Frame, Marked);

    // One pixel of each square of four by four, another one each frame, and a sixteenth of the picture past each edge
    static constexpr uint32 Step = 4;
    static constexpr uint32 MarginPart = 16;
    static constexpr uint32 GroupSize = 8;
    const FSceneView& View = Pass.Scene->View;
    const FVector2 Size = Pass.GetViewSize();
    const uint32 Turn = static_cast<uint32>(Pass.Frame * 7 % (Step * Step));
    FShadowMarkConstants Constants;
    Constants.Pages = Shadows.Pages;
    Constants.Depth = Pass.Images->Depth->TextureIndex;
    Constants.Step = Step;
    Constants.Offset[0] = Turn % Step;
    Constants.Offset[1] = Turn / Step;
    Constants.Size = Pass.Size;
    const uint32 Across = (Pass.Size.width + Step - 1) / Step;
    const uint32 Down = (Pass.Size.height + Step - 1) / Step;
    Constants.Margin[0] = Across / MarginPart;
    Constants.Margin[1] = Down / MarginPart;
    Constants.Forward = Pass.Forward;
    Constants.NearClip = LMathLibrary::Max(View.NearClip, 0.01f);
    Constants.Right = View.GetPictureRight(Size);
    Constants.Distance = View.Shadows.Distance;
    Constants.Up = View.GetPictureUp(Size);
    Constants.OrthographicDepth = View.IsPerspective() ? 0.0f : FCameraView::OrthographicDepth;
    const VkExtent2D Groups = VkExtent2D((Across + 2 * Constants.Margin[0] + GroupSize - 1) / GroupSize,
        (Down + 2 * Constants.Margin[1] + GroupSize - 1) / GroupSize);
    LVulkanSceneDrawsLibrary::Dispatch(Pass, EScenePipeline::ShadowMark, Constants, Groups);
}
