#include "Rendering/Vulkan/Library/FVulkanShadows.h"

#include "Rendering/Data/FDrawList.h"
#include "Rendering/Library/FRenderViews.h"
#include "Rendering/Library/FShadowCascades.h"
#include "Rendering/Vulkan/FVulkanBarriers.h"
#include "Rendering/Vulkan/Library/FVulkanPipelines.h"
#include "Rendering/Vulkan/Library/FVulkanSceneDraws.h"
#include "Rendering/Vulkan/MGpuZone.h"
#include "Rendering/Vulkan/MVulkanAssetStore.h"
#include "Rendering/Vulkan/MVulkanDevice.h"
#include "Rendering/Vulkan/MVulkanFrames.h"
#include "Rendering/Vulkan/MVulkanScenePipelines.h"
#include "Rendering/Vulkan/VulkanShaderTypes.h"

static constexpr FLogCategory LogVulkanShadows = FLogCategory("Vulkan");

// A kept shadow map whose key changed twice within this many seconds is drawn fresh each frame instead
static constexpr float SteadyKeySeconds = 1.0f;

FVulkanShadowFrame FVulkanShadows::Plan(
    FVulkanScenePass& Pass, const MInstanceScene& Instances, TUniquePtr<FVulkanImage>& ShadowMap)
{
    const FDrawScene& Scene = *Pass.Scene;
    const FSceneView& View = Scene.View;
    FVulkanViewState& State = *Pass.State;
    FVulkanShadowFrame Shadows;
    Shadows.Aspect = static_cast<float>(Pass.Size.width) / static_cast<float>(Pass.Size.height);
    Shadows.Resolution = FMath::Clamp(View.Shadows.Resolution, 256, 4096);

    // Only drawn when something casts. The farthest cascade is kept over frames, unless its key changed twice within a
    // short time, as when the sun keeps turning or the eye travels fast
    const bool bCasters = Instances.GetCasterCount() > 0;
    const FShadowCascade Key = bCasters ? FShadowCascades::BuildCached(View, Shadows.Aspect) : FShadowCascade();
    Shadows.bCacheFar = KeepFarCascade(Pass, Key, Shadows.Resolution);

    // Every cascade is a tile of the shared map: the others are drawn into it, and the kept one copied in from its own
    // map
    if (bCasters)
    {
        Shadows.Cascades = FShadowCascades::Build(View, Shadows.Aspect, Shadows.bCacheFar);
    }
    Shadows.CascadeCount = FMath::Min(Shadows.Cascades.Num(), MaxShadowCascades);
    Shadows.SharedCount = Shadows.CascadeCount - (Shadows.bCacheFar ? 1 : 0);
    if (Shadows.CascadeCount > 0)
    {
        ReserveShadowMap(*Pass.Device, ShadowMap, Shadows.Resolution);
    }
    Shadows.Map = ShadowMap.Get();
    Shadows.Sun = FShadowCascades::GetSunDirection(View, Shadows.bCacheFar);

    // The kept map's still casters allow one of its texels of level-of-detail error, kept within the depth bias so a
    // caster never strays past what its own surface is lifted by
    Shadows.KeptLodTexels = Scene.LodError > 0.0f ? FMath::Min(1.0f, View.Shadows.DepthBias) : 0.0f;

    // The kept map is drawn whole when its key or its allowed error changed or it is new; else only under the casters
    // that changed, as one rectangle around those regions
    if (Shadows.bCacheFar)
    {
        const uint64 Changed = Instances.GetChangedRegions(
            State.Kept, Shadows.Cascades[Shadows.SharedCount], View.Eye, Shadows.KeptLodTexels);
        Shadows.CachedArea = FShadowCascades::GetRegionArea(Changed, Shadows.Resolution, Shadows.DrawnRegions);
    }
    State.Kept.Scene = Instances.GetSerial();
    State.Kept.Changes = Instances.GetChangeSerial();
    Shadows.CachedRegions = FMath::CountBits(Shadows.DrawnRegions);
    Shadows.bWholeCached = Shadows.CachedRegions == FShadowCascades::RegionCount;

    // The kept cascade's moving casters are drawn over its still ones each frame. Culling sees a view for each cascade
    // drawn each frame, then the kept one's still casters where its map is drawn again, then its moving ones
    Shadows.bDrawMoving = Shadows.bCacheFar && Instances.GetMovingCasterCount() > 0;
    Shadows.ViewCount = Shadows.SharedCount + (Shadows.CachedRegions > 0 ? 1 : 0) + (Shadows.bDrawMoving ? 1 : 0);
    return Shadows;
}

void FVulkanShadows::WriteCascades(const FVulkanShadowFrame& Shadows, FSceneConstants& OutConstants)
{
    OutConstants.CascadeCount = static_cast<uint32>(Shadows.CascadeCount);
    for (int32 Index = 0; Index < Shadows.CascadeCount; ++Index)
    {
        // The shared map's tiles may be larger than this view's cascades, which then use the top-left part of each
        const FShadowCascade& Cascade = Shadows.Cascades[Index];
        const float MapSide = static_cast<float>(Shadows.Map->Extent.width);
        const float Side = static_cast<float>(Shadows.Resolution) / MapSide;
        const VkOffset2D Origin = GetTileOrigin(Index, static_cast<int32>(Shadows.Map->Extent.width) / 2);
        const bool bKept = Index >= Shadows.SharedCount;
        FCascadeConstants& Written = OutConstants.Cascades[Index];
        Written.ViewProjection = Cascade.ViewProjection;
        Written.Tile[0] = static_cast<float>(Origin.x) / MapSide;
        Written.Tile[1] = static_cast<float>(Origin.y) / MapSide;
        Written.Tile[2] = Side;
        Written.Tile[3] = Side;
        Written.TexelSize = Cascade.TexelSize;
        Written.DepthPerCentimeter = 1.0f / FMath::Max(Cascade.DepthRange, 1.0f);
        Written.TileTexel = 1.0f / static_cast<float>(Shadows.Resolution);
        Written.TextureIndex = Shadows.Map->TextureIndex;
        Written.RedrawnRegions[0] = bKept ? static_cast<uint32>(Shadows.DrawnRegions) : 0u;
        Written.RedrawnRegions[1] = bKept ? static_cast<uint32>(Shadows.DrawnRegions >> 32) : 0u;
        Written.Kept = bKept ? 1u : 0u;
        Written.SplitDistance = Cascade.SplitDistance;
    }
}

void FVulkanShadows::Record(
    FVulkanScenePass& Pass, const MInstanceScene& Instances, const FVulkanShadowFrame& Shadows)
{
    if (Shadows.CascadeCount == 0)
    {
        return;
    }
    const MGpuZone Zone(*Pass.Frames, Pass.Commands, "GPU.Shadows");
    FVulkanImage& Map = *Shadows.Map;
    const int32 SharedCount = Shadows.SharedCount;
    if (SharedCount > 0)
    {
        RecordCascades(Pass, Shadows, TArrayView<const FShadowCascade>(Shadows.Cascades.GetData(), SharedCount), 0, 0,
            1, Map, VkRect2D(VkOffset2D(0, 0), Map.Extent), false);
    }
    if (Shadows.CachedRegions > 0)
    {
        // The kept map holds only the far cascade's tile
        FVulkanViewState& State = *Pass.State;
        const FShadowMapArea& Area = Shadows.CachedArea;
        const VkRect2D Drawn = VkRect2D(VkOffset2D(Area.Left, Area.Top),
            VkExtent2D(static_cast<uint32>(Area.Width), static_cast<uint32>(Area.Height)));
        RecordCascades(Pass, Shadows, TArrayView<const FShadowCascade>(&Shadows.Cascades[SharedCount], 1), SharedCount,
            0, 1 + SharedCount, *State.CachedMap, Drawn, false);
        Pass.Frames->CountShadowRegions(Shadows.CachedRegions);
        State.Kept.Cascade = Shadows.Cascades[SharedCount];
        State.Kept.LodTexels = Shadows.KeptLodTexels;
    }
    if (Shadows.bCacheFar)
    {
        RecordKeptCascade(Pass, Shadows, Shadows.bDrawMoving ? Shadows.ViewCount : IndexNone);
        Pass.Frames->CountMovingCasters(Instances.GetMovingCasterCount());
    }
}

void FVulkanShadows::AddCascadeVolumes(
    FVulkanScenePass& Pass, const FVulkanShadowFrame& Shadows, TArray<FDrawShape>& OutShapes)
{
    // Lines relative to the eye, over the scene's surfaces: each slice's edges, and a ray toward the sun from each
    // corner
    const FSceneView& View = Pass.Scene->View;
    const TArrayView<const FShadowCascade> Cascades(Shadows.Cascades.GetData(), Shadows.CascadeCount);
    const int32 SlicedCount = Shadows.SharedCount + (Shadows.bDrawMoving ? 1 : 0);
    const auto AddLine = [&OutShapes](const FVector& From, const FVector& To, FColor Color, float Width)
    {
        FDrawShape Line;
        Line.From = From;
        Line.Size = Width;
        Line.To = To;
        Line.Color = Color.GetPacked();
        Line.OnTop = 1;
        OutShapes.Add(Line);
    };
    const TArrayView<const FColor> Ramp = FRenderViews::GetCascadeColors();
    for (int32 Index = 0; Index < FMath::Min(SlicedCount, Ramp.Num()); ++Index)
    {
        const TStaticArray<FVector, 8> Corners = FShadowCascades::GetCasterSlice(View, Shadows.Aspect, Cascades, Index);
        const FVector Ray = -Shadows.Sun * (2.0f * Cascades[Index].HalfWidth);
        for (int32 Corner = 0; Corner < 8; ++Corner)
        {
            // Each edge once, from the corner whose bit along it is clear
            for (int32 Axis = 0; Axis < 3; ++Axis)
            {
                if ((Corner & (1 << Axis)) == 0)
                {
                    AddLine(Corners[Corner], Corners[Corner | (1 << Axis)], Ramp[Index], 2.0f);
                }
            }
            AddLine(Corners[Corner], Corners[Corner] + Ray, Ramp[Index], 1.0f);
        }
    }
}

bool FVulkanShadows::KeepFarCascade(FVulkanScenePass& Pass, const FShadowCascade& Key, int32 Resolution)
{
    FVulkanViewState& State = *Pass.State;
    MVulkanDevice& Device = *Pass.Device;
    State.SinceKeyChange += Pass.Scene->DeltaTime;
    if (Key.bCached && !FShadowCascades::HasSameKey(Key, State.LastKey))
    {
        State.BetweenKeyChanges = State.SinceKeyChange;
        State.SinceKeyChange = 0.0f;
        State.LastKey = Key;
    }
    const bool bSteady = State.BetweenKeyChanges > SteadyKeySeconds || State.SinceKeyChange > SteadyKeySeconds;
    bool bKeep = Pass.Scene->bShadowCache && Key.bCached && !State.bCachedMapFailed && bSteady;

    // The kept cascade's still casters have a map of their own, kept over frames, and the cascade is drawn fresh each
    // frame when there is no memory for it
    if (bKeep && (!State.CachedMap.IsValid() || State.CachedMap->Extent.width != static_cast<uint32>(Resolution)))
    {
        Device.ReleaseLater(MoveTemp(State.CachedMap));
        State.Kept = {};
        const uint32 Side = static_cast<uint32>(Resolution);
        TResult<TUniquePtr<FVulkanImage>> Map = Device.CreateImage(Side, Side, MVulkanScenePipelines::DepthFormat,
            VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT, "Cached shadow map");
        if (Map.IsOk())
        {
            State.CachedMap = Map.StealValue();
        }
        else
        {
            FLog::Warning(LogVulkanShadows,
                "A view draws its farthest shadow cascade every frame, as there is no GPU memory to keep it. {}",
                Map.GetError().Message);
            State.bCachedMapFailed = true;
            bKeep = false;
        }
    }
    if (bKeep)
    {
        State.CachedFrame = Pass.Frame;
        return true;
    }

    // A map not used for a while gives its memory back
    State.Kept = {};
    if (State.CachedMap.IsValid() && State.CachedFrame + UnusedSceneFrames < Pass.Frame)
    {
        Device.ReleaseLater(MoveTemp(State.CachedMap));
    }
    return false;
}

void FVulkanShadows::ReserveShadowMap(MVulkanDevice& Device, TUniquePtr<FVulkanImage>& ShadowMap, int32 Resolution)
{
    // The map only grows, so views asking for different resolutions in one frame share it
    const uint32 Side = static_cast<uint32>(Resolution) * 2;
    if (ShadowMap.IsValid() && ShadowMap->Extent.width >= Side)
    {
        return;
    }
    Device.ReleaseLater(MoveTemp(ShadowMap));
    ShadowMap = Device.MakeTarget(VkExtent2D(Side, Side), MVulkanScenePipelines::DepthFormat, "Shadow map",
        VK_IMAGE_USAGE_TRANSFER_DST_BIT);
}

void FVulkanShadows::RecordCascades(FVulkanScenePass& Pass, const FVulkanShadowFrame& Shadows,
    TArrayView<const FShadowCascade> Cascades, int32 FirstZone, int32 FirstTile, int32 FirstView, FVulkanImage& Map,
    VkRect2D Area, bool bKeep)
{
    const VkCommandBuffer Commands = Pass.Commands;
    MVulkanFrames& Frames = *Pass.Frames;
    const int32 Resolution = Shadows.Resolution;

    // Drawing a part of a map keeps the rest, which must have been drawn before
    const bool bWhole = Area.offset.x == 0 && Area.offset.y == 0 && Area.extent.width == Map.Extent.width
        && Area.extent.height == Map.Extent.height;
    ENGINE_CHECKF(bWhole || Map.LastUse != EGpuUse::None, "A part of a shadow map is drawn before the whole of it.");
    const FGpuAccess Drawn[] = {
        FGpuAccess(Map, EGpuUse::DepthTarget),
        FGpuAccess(*Pass.GetSlot().DrawCommands, EGpuUse::IndirectRead),
        FGpuAccess(*Pass.GetSlot().Visible, EGpuUse::ShaderRead),
        FGpuAccess(*Pass.Gpu->Primitives, EGpuUse::ShaderRead),
        FGpuAccess(*Pass.Gpu->Sections, EGpuUse::ShaderRead),
    };
    FVulkanBarriers::Use(Commands, Pass.Frame, Drawn);
    FVulkanPipelines::BeginRendering(
        Commands, Area, VK_NULL_HANDLE, Map.View, bKeep ? VK_ATTACHMENT_LOAD_OP_LOAD : VK_ATTACHMENT_LOAD_OP_CLEAR);

    // Each cascade timed on its own, drawn into its tile within Area
    static constexpr const char* CascadeZones[MaxShadowCascades] = {
        "GPU.Shadows.0", "GPU.Shadows.1", "GPU.Shadows.2", "GPU.Shadows.3"};
    const int32 TileSide = static_cast<int32>(Shadows.Map->Extent.width) / 2;
    const int32 AreaRight = Area.offset.x + static_cast<int32>(Area.extent.width);
    const int32 AreaBottom = Area.offset.y + static_cast<int32>(Area.extent.height);
    for (int32 Cascade = 0; Cascade < Cascades.Num(); ++Cascade)
    {
        const MGpuZone Zone(Frames, Commands, CascadeZones[FirstZone + Cascade]);
        const VkOffset2D Origin = GetTileOrigin(FirstTile + Cascade, TileSide);
        const VkViewport Viewport = VkViewport(static_cast<float>(Origin.x), static_cast<float>(Origin.y),
            static_cast<float>(Resolution), static_cast<float>(Resolution), 0.0f, 1.0f);
        const int32 Left = FMath::Max(Origin.x, Area.offset.x);
        const int32 Top = FMath::Max(Origin.y, Area.offset.y);
        const int32 Right = FMath::Min(Origin.x + Resolution, AreaRight);
        const int32 Bottom = FMath::Min(Origin.y + Resolution, AreaBottom);
        const VkExtent2D Inside = VkExtent2D(
            static_cast<uint32>(FMath::Max(Right - Left, 0)), static_cast<uint32>(FMath::Max(Bottom - Top, 0)));
        const VkRect2D Scissor = VkRect2D(VkOffset2D(Left, Top), Inside);
        vkCmdSetViewport(Commands, 0, 1, &Viewport);
        vkCmdSetScissor(Commands, 0, 1, &Scissor);
        FShadowConstants Constants;
        Constants.ViewProjection = Cascades[Cascade].ViewProjection;
        Constants.Eye = Pass.Scene->View.Eye;
        Constants.Primitives = Pass.Gpu->Primitives->Address;
        Constants.Sections = Pass.Gpu->Sections->Address;
        Constants.Visible = Pass.GetSlot().Visible->Address;
        Constants.Materials = Pass.Meshes->GetMaterialBuffer().Address;
        Pass.Pipelines->PushConstants(Commands, Constants);

        // The cascade's draws follow the camera's and those of the views before it
        FVulkanSceneDraws::DrawBatches(Pass, (FirstView + Cascade) * Pass.Batches.Num(), EScenePipeline::Shadow);
    }
    Frames.CountCascades(Cascades.Num());
    vkCmdEndRendering(Commands);
}

void FVulkanShadows::RecordKeptCascade(
    FVulkanScenePass& Pass, const FVulkanShadowFrame& Shadows, int32 MovingView)
{
    // The still casters' map copied whole into the cascade's tile: the shared map is drawn by every view, so the tile
    // cannot keep it
    const VkCommandBuffer Commands = Pass.Commands;
    FVulkanImage& CachedMap = *Pass.State->CachedMap;
    FVulkanImage& Map = *Shadows.Map;
    const int32 Tile = Shadows.SharedCount;
    const uint32 Side = static_cast<uint32>(Shadows.Resolution);
    const VkOffset2D Origin = GetTileOrigin(Tile, static_cast<int32>(Map.Extent.width) / 2);
    {
        const MGpuZone Zone(*Pass.Frames, Commands, "GPU.Shadows.Copy");
        const FGpuAccess Copied[] = {
            FGpuAccess(CachedMap, EGpuUse::TransferRead), FGpuAccess(Map, EGpuUse::TransferWrite)};
        FVulkanBarriers::Use(Commands, Pass.Frame, Copied);
        VkImageCopy Region;
        Region.srcSubresource = VkImageSubresourceLayers(VK_IMAGE_ASPECT_DEPTH_BIT, 0, 0, 1);
        Region.dstSubresource = Region.srcSubresource;
        Region.dstOffset = VkOffset3D(Origin.x, Origin.y, 0);
        Region.extent = VkExtent3D(Side, Side, 1);
        vkCmdCopyImage(Commands, CachedMap.Image, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, Map.Image,
            VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &Region);
    }

    // Then the moving casters drawn over them, tested against their depth
    if (MovingView != IndexNone)
    {
        const TArrayView<const FShadowCascade> Kept(&Shadows.Cascades[Tile], 1);
        const VkRect2D Area = VkRect2D(Origin, VkExtent2D(Side, Side));
        RecordCascades(Pass, Shadows, Kept, Tile, Tile, MovingView, Map, Area, true);
    }
}

VkOffset2D FVulkanShadows::GetTileOrigin(int32 Tile, int32 TileSide)
{
    return VkOffset2D((Tile % 2) * TileSide, (Tile / 2) * TileSide);
}
