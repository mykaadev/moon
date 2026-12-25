#include "Rendering/Vulkan/Library/FVulkanShadows.h"

#include "Rendering/Data/FDrawList.h"
#include "Rendering/FCameraView.h"
#include "Rendering/Library/FShadowPages.h"
#include "Rendering/Vulkan/Library/FVulkanClusters.h"
#include "Rendering/Vulkan/Library/FVulkanCulling.h"
#include "Rendering/Vulkan/Library/FVulkanPipelines.h"
#include "Rendering/Vulkan/Library/FVulkanSceneDraws.h"
#include "Rendering/Vulkan/Library/FVulkanWind.h"
#include "Rendering/Vulkan/MGpuZone.h"
#include "Rendering/Vulkan/MVulkanAssetStore.h"
#include "Rendering/Vulkan/MVulkanDevice.h"
#include "Rendering/Vulkan/MVulkanFrames.h"

#include <cstddef>
#include <cstring>

// A sun that turned twice within this many seconds is followed exactly, and all pages are drawn each frame
static constexpr float SteadySunSeconds = 1.0f;

FVulkanShadowFrame FVulkanShadows::Plan(FVulkanScenePass& Pass, const MInstanceScene& Instances)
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
    Shadows.LevelCount = FShadowPages::GetLevelCount(View.Shadows.Distance);
    Shadows.PageCount = FShadowPages::GetPageCount(Pass.Size.width, Pass.Size.height);

    // Casters may stray by two texels, which the biases cover
    Shadows.CasterTexels = Scene.DetailError > 0.0f ? FMath::Min(2.0f, View.Shadows.DepthBias + View.Shadows.NormalBias) : 0.0f;
    FVulkanShadowKey Now;
    Now.Scene = Instances.GetSerial();
    Now.Changes = Instances.GetChangeSerial();
    Now.Sun = Shadows.Sun;
    Now.Distance = View.Shadows.Distance;
    Now.LevelCount = Shadows.LevelCount;
    Now.PageCount = Shadows.PageCount;
    Now.CasterTexels = Shadows.CasterTexels;
    const FShadowPages::FAxes Axes = FShadowPages::GetAxes(Shadows.Sun);
    for (int32 Level = 0; Level < Shadows.LevelCount; ++Level)
    {
        Now.Levels[Level] = FShadowPages::GetLevel(Axes, View.Eye, Level);
    }

    // What the camera saw stays true under another light; the pages themselves do not
    const bool bNew = Reserve(Pass, Shadows);
    const bool bKept = !bNew && State.ShadowKey.IsSet();
    const FVulkanShadowKey Last = bKept ? State.ShadowKey.GetValue() : Now;
    Shadows.bForgetAll = !bKept || Last.LevelCount != Now.LevelCount || Last.PageCount != Now.PageCount;
    Shadows.bTurned = !(Last.Sun == Now.Sun);
    const bool bSameCasters = Last.Scene == Now.Scene && (Last.Changes == Now.Changes || Last.Changes + 1 == Now.Changes);
    const bool bSameMap = !Shadows.bTurned && Last.Distance == Now.Distance && Last.CasterTexels == Now.CasterTexels;
    Shadows.bForgetPages = Shadows.bForgetAll || !Scene.bShadowCache || !bSameCasters || !bSameMap;

    // The casters that changed, whose pages are drawn again
    if (!Shadows.bForgetPages)
    {
        TArray<MInstanceScene::FSphere> Changed;
        if (Last.Changes != Now.Changes)
        {
            const TArrayView<const MInstanceScene::FSphere> Casters = Instances.GetChangedCasters();
            Changed.Append(Casters.GetData(), Casters.Num());
        }
        FVulkanWind::AddCasters(Pass, Instances, Shadows, Changed);
        Shadows.ChangedCount = Changed.Num();
        if (Changed.Num() > 0)
        {
            const uint64 Bytes = static_cast<uint64>(Changed.Num()) * sizeof(MInstanceScene::FSphere);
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

FVector FVulkanShadows::UpdateSun(FVulkanScenePass& Pass)
{
    FVulkanViewState& State = *Pass.State;
    const FVector Step = FShadowPages::GetSunDirection(Pass.Scene->View, true);
    State.SinceSunStep += Pass.Scene->DeltaTime;
    if (!(Step == State.SunStep))
    {
        State.BetweenSunSteps = State.SinceSunStep;
        State.SinceSunStep = 0.0f;
        State.SunStep = Step;
    }
    const bool bSteady = State.BetweenSunSteps > SteadySunSeconds || State.SinceSunStep > SteadySunSeconds;
    return Pass.Scene->bShadowCache && bSteady ? Step : FShadowPages::GetSunDirection(Pass.Scene->View, false);
}

FVulkanShadows::FLayout FVulkanShadows::GetLayout(int32 LevelCount, int32 PageCount)
{
    const uint64 Places = static_cast<uint64>(LevelCount) * static_cast<uint64>(FShadowPages::PagesPerLevel);
    const uint64 Pages = static_cast<uint64>(PageCount);
    FLayout Layout;
    Layout.Table = Layout.Marks + Places * sizeof(uint32);
    Layout.Pages = Layout.Table + Places * sizeof(uint32);
    Layout.State = Layout.Pages + Pages * sizeof(FShadowPageRecord);
    Layout.Rows = Layout.State + sizeof(FShadowPageState);
    Layout.ChangedRows = Layout.Rows + static_cast<uint64>(LevelCount * FShadowPages::PagesAcross) * sizeof(uint64);
    Layout.Counts = Layout.ChangedRows + (Layout.ChangedRows - Layout.Rows);
    Layout.Blocks = Layout.Counts + sizeof(FShadowPageCounts);
    Layout.Asking = Layout.Blocks + static_cast<uint64>(LevelCount * FShadowPages::BlocksPerLevel) * sizeof(uint32);
    Layout.Offered = Layout.Asking + Places * sizeof(uint32);
    Layout.Drawn = Layout.Offered + Pages * sizeof(uint32);
    Layout.End = Layout.Drawn + Pages * sizeof(uint32);
    return Layout;
}

bool FVulkanShadows::Reserve(FVulkanScenePass& Pass, const FVulkanShadowFrame& Shadows)
{
    MVulkanDevice& Device = *Pass.Device;
    FVulkanViewState& State = *Pass.State;
    const VkExtent2D Pool = VkExtent2D(static_cast<uint32>(FShadowPages::PoolAcross * FShadowPages::PageTexels),
        static_cast<uint32>(Shadows.PageCount / FShadowPages::PoolAcross * FShadowPages::PageTexels));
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
        static constexpr int32 Side = FShadowPages::TileTexels;
        const int32 Rows = FShadowPages::GetTileCount(Shadows.PageCount) / FShadowPages::TilesAcross;
        Tiles = Device.MakeTarget(
            VkExtent2D(static_cast<uint32>(FShadowPages::TilesAcross * Side), static_cast<uint32>(Rows * Side)),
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

void FVulkanShadows::ReleaseUnused(FVulkanScenePass& Pass)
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

void FVulkanShadows::WritePages(FVulkanScenePass& Pass, const FVulkanShadowFrame& Shadows, const FVulkanShadowKey& Now,
    const FVulkanShadowKey& Last)
{
    const FSceneView& View = Pass.Scene->View;
    const FVulkanViewState& State = *Pass.State;
    const FShadowPages::FAxes Axes = FShadowPages::GetAxes(Shadows.Sun);
    const FShadowPages::FDepthCell Depth = FShadowPages::GetDepthCell(Axes, View.Eye, View.Shadows.Distance);
    const VkExtent2D Pool = State.ShadowMap->Extent;
    const FVulkanImage& Tiles = *Pass.Images->ShadowTiles;

    // Texels come out from half a pixel to a whole one wide, as the filter spreads over a few of them
    const FDetailView Detail =
        FVulkanCulling::GetDetailView(*Pass.Scene, 1.0f / FMath::Max(View.Shadows.Sharpness, 0.01f));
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
    Pages.TileCount = static_cast<uint32>(FShadowPages::GetTileCount(Shadows.PageCount));
    Pages.TilesTexel =
        FVector2(1.0f / static_cast<float>(Tiles.Extent.width), 1.0f / static_cast<float>(Tiles.Extent.height));
    Pages.DetailBase = Detail.Base;
    Pages.DetailPerDistance = Detail.PerDistance;
    Pages.Table = Memory + Layout.Table;
    Pages.Marks = Memory + Layout.Marks;
    Pages.Pages = Memory + Layout.Pages;
    Pages.Rows = Memory + Layout.Rows;
    Pages.ChangedRows = Memory + Layout.ChangedRows;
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

void FVulkanShadows::Empty(FVulkanScenePass& Pass, uint64 Start, uint64 End)
{
    vkCmdFillBuffer(Pass.Commands, Pass.State->ShadowMemory->Buffer, Start, End - Start, 0);
}

void FVulkanShadows::Forget(FVulkanScenePass& Pass, const FVulkanShadowFrame& Shadows)
{
    // Each part follows the one before it, so what is emptied together is one fill
    const FVulkanViewState& State = *Pass.State;
    const FLayout Layout = GetLayout(Shadows.LevelCount, Shadows.PageCount);
    const FGpuAccess Emptied[] = {FGpuAccess(*State.ShadowMemory, EGpuUse::TransferWrite),
        FGpuAccess(*State.ShadowInstanceCount, EGpuUse::TransferWrite)};
    FVulkanBarriers::Use(Pass.Commands, Pass.Frame, TArrayView<const FGpuAccess>(Emptied, Shadows.bForgetPages ? 2 : 1));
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

void FVulkanShadows::RecordPages(FVulkanScenePass& Pass, const FVulkanShadowFrame& Shadows)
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
    Update.FirstSwaying = static_cast<uint32>(Shadows.FirstSwaying);
    Update.SwayingLevels = Shadows.SwayingLevels;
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
        FVulkanBarriers::Use(Pass.Commands, Pass.Frame, TArrayView<const FGpuAccess>(Used, Count));
    };
    const uint32 PageGroups = (static_cast<uint32>(Shadows.PageCount) + 63) / 64;
    const uint32 Levels = static_cast<uint32>(Shadows.LevelCount);
    if (Shadows.ChangedCount > 0)
    {
        Wait(EGpuUse::ShaderWrite);
        FVulkanSceneDraws::Dispatch(
            Pass, EScenePipeline::ShadowChange, Update, VkExtent2D((Update.ChangedCount + 63) / 64, Levels));
    }
    Wait(EGpuUse::ShaderWrite);
    FVulkanSceneDraws::Dispatch(Pass, EScenePipeline::ShadowKeep, Update, VkExtent2D(PageGroups, 1));
    Wait(EGpuUse::ShaderWrite);
    FVulkanSceneDraws::Dispatch(Pass, EScenePipeline::ShadowAsk, Update,
        VkExtent2D(Levels * static_cast<uint32>(FShadowPages::PagesPerLevel) / 64, 1));
    Wait(EGpuUse::ShaderWrite);
    FVulkanSceneDraws::Dispatch(Pass, EScenePipeline::ShadowPlan, Update);
    Wait(EGpuUse::IndirectRead);
    FVulkanSceneDraws::Dispatch(Pass, EScenePipeline::ShadowOffer, Update, VkExtent2D(PageGroups, 1));
    Wait(EGpuUse::IndirectRead);
    Pass.Bind(EScenePipeline::ShadowGive);
    Pass.Pipelines->PushConstants(Commands, Update);
    vkCmdDispatchIndirect(Commands, State.ShadowArgs->Buffer, offsetof(FShadowArgs, GiveGroups));
    Wait(EGpuUse::IndirectRead);
    FVulkanSceneDraws::Dispatch(Pass, EScenePipeline::ShadowTile, Update,
        VkExtent2D((Levels * static_cast<uint32>(FShadowPages::BlocksPerLevel) + 63) / 64, 1));

    // This frame's casters are counted from zero
    FVulkanBarriers::Use(Commands, Pass.Frame, FGpuAccess(*State.ShadowInstanceCount, EGpuUse::TransferWrite));
    vkCmdFillBuffer(Commands, State.ShadowInstanceCount->Buffer, 0, VK_WHOLE_SIZE, 0);
}

void FVulkanShadows::AddCullAccesses(const FVulkanScenePass& Pass, TArrayView<FGpuAccess> Accesses, int32& Count)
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

void FVulkanShadows::Cull(FVulkanScenePass& Pass, const FCullConstants& Cull)
{
    if (Pass.ShadowLevels == 0)
    {
        return;
    }
    Pass.Bind(EScenePipeline::ShadowCull);
    Pass.Pipelines->PushConstants(Pass.Commands, Cull);
    vkCmdDispatchIndirect(Pass.Commands, Pass.State->ShadowArgs->Buffer, offsetof(FShadowArgs, CullGroups));
}

void FVulkanShadows::Record(FVulkanScenePass& Pass, const FVulkanShadowFrame& Shadows)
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
    FVulkanClusters::AddAccesses(Pass, Drawn, DrawnCount);
    FVulkanBarriers::Use(Commands, Pass.Frame, TArrayView<const FGpuAccess>(Drawn, DrawnCount));
    FVulkanPipelines::BeginRendering(
        Commands, VkRect2D(VkOffset2D(0, 0), Tiles.Extent), VK_NULL_HANDLE, Tiles.View, VK_ATTACHMENT_LOAD_OP_CLEAR);
    FVulkanPipelines::SetFullViewport(Commands, Tiles.Extent);
    FShadowConstants Constants;
    Constants.Eye = Pass.Scene->View.Eye;
    Constants.Primitives = Pass.Gpu->Primitives->Address;
    Constants.Sections = Pass.Gpu->Sections->Address;
    Constants.Instances = State.ShadowInstances->Address;
    Constants.Materials = Pass.Meshes->GetMaterialBuffer().Address;
    Constants.Pages = Shadows.Pages;
    Constants.Wind = Pass.Wind;

    // The casters' draws follow the camera's
    Pass.Pipelines->PushConstants(Commands, Constants);
    FVulkanSceneDraws::DrawBatches(Pass, Pass.Batches.Num(), EScenePipeline::Shadow);
    vkCmdEndRendering(Commands);

    const MGpuZone CopyZone(*Pass.Frames, Commands, "GPU.Shadows.Copy");
    // The pages drawn are copied over what they held, and the others stay as they are
    FVulkanImage& Map = *State.ShadowMap;
    const FGpuAccess Copied[] = {FGpuAccess(Map, EGpuUse::DepthTarget), FGpuAccess(Tiles, EGpuUse::ShaderRead)};
    FVulkanBarriers::Use(Commands, Pass.Frame, Copied);
    FVulkanPipelines::BeginRendering(
        Commands, VkRect2D(VkOffset2D(0, 0), Map.Extent), VK_NULL_HANDLE, Map.View, VK_ATTACHMENT_LOAD_OP_LOAD);
    FVulkanPipelines::SetFullViewport(Commands, Map.Extent);
    Pass.Bind(EScenePipeline::ShadowCopy);
    Pass.Pipelines->PushConstants(Commands, Constants);
    vkCmdDrawIndirect(Commands, State.ShadowArgs->Buffer, offsetof(FShadowArgs, CopyCorners), 1, sizeof(FShadowArgs));
    Pass.Frames->CountDraws(1);
    vkCmdEndRendering(Commands);
}

void FVulkanShadows::AddReadAccesses(const FVulkanScenePass& Pass, TArrayView<FGpuAccess> Accesses, int32& Count)
{
    if (Pass.ShadowLevels == 0)
    {
        return;
    }
    Accesses[Count++] = FGpuAccess(*Pass.State->ShadowMap, EGpuUse::ShaderRead);
    Accesses[Count++] = FGpuAccess(*Pass.State->ShadowMemory, EGpuUse::ShaderRead);
}

void FVulkanShadows::Mark(FVulkanScenePass& Pass, const FVulkanShadowFrame& Shadows, bool bMore)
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
        FVulkanBarriers::Use(Commands, Pass.Frame, FGpuAccess(Memory, EGpuUse::TransferWrite));
        Empty(Pass, 0, GetLayout(Shadows.LevelCount, Shadows.PageCount).Table);
    }
    const FGpuAccess Marked[] = {
        FGpuAccess(Memory, EGpuUse::ShaderWrite), FGpuAccess(*Pass.Images->Depth, EGpuUse::ShaderRead)};
    FVulkanBarriers::Use(Commands, Pass.Frame, Marked);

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
    Constants.NearClip = FMath::Max(View.NearClip, 0.01f);
    Constants.Right = View.GetPictureRight(Size);
    Constants.Distance = View.Shadows.Distance;
    Constants.Up = View.GetPictureUp(Size);
    Constants.OrthographicDepth = View.IsPerspective() ? 0.0f : FCameraView::OrthographicDepth;
    const VkExtent2D Groups = VkExtent2D((Across + 2 * Constants.Margin[0] + GroupSize - 1) / GroupSize,
        (Down + 2 * Constants.Margin[1] + GroupSize - 1) / GroupSize);
    FVulkanSceneDraws::Dispatch(Pass, EScenePipeline::ShadowMark, Constants, Groups);
}
