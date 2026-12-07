#include "Rendering/Vulkan/Library/FVulkanShadows.h"

#include "Rendering/Data/FDrawList.h"
#include "Rendering/Library/FRenderViews.h"
#include "Rendering/Library/FShadowCascades.h"
#include "Rendering/Vulkan/FVulkanBarriers.h"
#include "Rendering/Vulkan/Library/FVulkanSceneDraws.h"
#include "Rendering/Vulkan/MVulkanDevice.h"
#include "Rendering/Vulkan/MVulkanFrames.h"
#include "Rendering/Vulkan/MVulkanScenePipelines.h"
#include "Rendering/Vulkan/VulkanShaderTypes.h"

static constexpr FLogCategory LogVulkanShadows{"Vulkan"};

// A kept shadow map whose key changed twice within this many seconds is drawn fresh each frame instead
static constexpr float SteadyKeySeconds = 1.0f;

FVulkanShadowFrame FVulkanShadows::Plan(
    const FVulkanScenePass& Pass, const MInstanceScene& Instances, TUniquePtr<FVulkanImage>& ShadowMap)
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
        OutConstants.Cascades[Index] = {
            .ViewProjection = Cascade.ViewProjection,
            .Tile = {static_cast<float>(Origin.x) / MapSide, static_cast<float>(Origin.y) / MapSide, Side, Side},
            .TexelSize = Cascade.TexelSize,
            .DepthPerCentimeter = 1.0f / FMath::Max(Cascade.DepthRange, 1.0f),
            .TileTexel = 1.0f / static_cast<float>(Shadows.Resolution),
            .TextureIndex = Shadows.Map->TextureIndex,
            .RedrawnRegions = {bKept ? static_cast<uint32>(Shadows.DrawnRegions) : 0u,
                bKept ? static_cast<uint32>(Shadows.DrawnRegions >> 32) : 0u},
            .Kept = bKept ? 1u : 0u,
            .SplitDistance = Cascade.SplitDistance,
        };
    }
}

void FVulkanShadows::Record(
    const FVulkanScenePass& Pass, const MInstanceScene& Instances, const FVulkanShadowFrame& Shadows)
{
    if (Shadows.CascadeCount == 0)
    {
        return;
    }
    Pass.Frames->BeginZone(Pass.Commands, "GPU.Shadows");
    FVulkanImage& Map = *Shadows.Map;
    const int32 SharedCount = Shadows.SharedCount;
    if (SharedCount > 0)
    {
        RecordCascades(Pass, Shadows, TArrayView<const FShadowCascade>(Shadows.Cascades.GetData(), SharedCount), 0, 0,
            1, Map, {{0, 0}, Map.Extent}, false);
    }
    if (Shadows.CachedRegions > 0)
    {
        // The kept map holds only the far cascade's tile
        FVulkanViewState& State = *Pass.State;
        const FShadowMapArea& Area = Shadows.CachedArea;
        const VkRect2D Drawn{
            {Area.Left, Area.Top}, {static_cast<uint32>(Area.Width), static_cast<uint32>(Area.Height)}};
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
    Pass.Frames->EndZone(Pass.Commands);
}

void FVulkanShadows::AddCascadeVolumes(
    const FVulkanScenePass& Pass, const FVulkanShadowFrame& Shadows, TArray<FDrawShape>& OutShapes)
{
    // Lines relative to the eye, over the scene's surfaces: each slice's edges, and a ray toward the sun from each
    // corner
    const FSceneView& View = Pass.Scene->View;
    const TArrayView<const FShadowCascade> Cascades(Shadows.Cascades.GetData(), Shadows.CascadeCount);
    const int32 SlicedCount = Shadows.SharedCount + (Shadows.bDrawMoving ? 1 : 0);
    const auto AddLine = [&OutShapes](const FVector& From, const FVector& To, FColor Color, float Width)
    {
        OutShapes.Add(FDrawShape{.From = {From.X, From.Y, From.Z},
            .Size = Width,
            .To = {To.X, To.Y, To.Z},
            .Color = Color.GetPacked(),
            .Kind = EShapeKind::Line,
            .Texture = 0,
            .OnTop = 1,
            .Unused = 0});
    };
    const TArrayView<const FColor> Ramp = FRenderViews::GetRamp(ESceneViewMode::ShadowCascades);
    for (int32 Index = 0; Index < FMath::Min(SlicedCount, Ramp.Num()); ++Index)
    {
        FVector Corners[8];
        FShadowCascades::GetCasterSlice(View, Shadows.Aspect, Cascades, Index, Corners);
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

bool FVulkanShadows::KeepFarCascade(const FVulkanScenePass& Pass, const FShadowCascade& Key, int32 Resolution)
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
    static constexpr VkImageUsageFlags Usage =
        VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT;
    TResult<TUniquePtr<FVulkanImage>> Map =
        Device.CreateImage(Side, Side, MVulkanScenePipelines::DepthFormat, Usage, "Shadow map");
    ENGINE_CHECKF(Map.IsOk(), "{}", Map.GetError().Message);
    ShadowMap = Map.StealValue();
    Device.AddTexture(*ShadowMap);
}

void FVulkanShadows::RecordCascades(const FVulkanScenePass& Pass, const FVulkanShadowFrame& Shadows,
    TArrayView<const FShadowCascade> Cascades, int32 FirstZone, int32 FirstTile, int32 FirstView, FVulkanImage& Map,
    VkRect2D Area, bool bKeep)
{
    const VkCommandBuffer Commands = Pass.Commands;
    MVulkanFrames& Frames = *Pass.Frames;
    const FVulkanViewState& State = *Pass.State;
    const int32 Resolution = Shadows.Resolution;

    // Drawing a part of a map keeps the rest, which must have been drawn before
    const bool bWhole = Area.offset.x == 0 && Area.offset.y == 0 && Area.extent.width == Map.Extent.width
        && Area.extent.height == Map.Extent.height;
    ENGINE_CHECKF(bWhole || Map.LastUse != EGpuUse::None, "A part of a shadow map is drawn before the whole of it.");
    const FGpuAccess Drawn[] = {
        {.Image = &Map, .Use = EGpuUse::DepthTarget},
        {.Buffer = State.DrawCommands[Pass.Slot].Get(), .Use = EGpuUse::IndirectRead},
        {.Buffer = State.Visible[Pass.Slot].Get(), .Use = EGpuUse::ShaderRead},
        {.Buffer = Pass.Gpu->Primitives.Get(), .Use = EGpuUse::ShaderRead},
        {.Buffer = Pass.Gpu->Sections.Get(), .Use = EGpuUse::ShaderRead},
    };
    FVulkanBarriers::Use(Commands, Pass.Frame, Drawn);
    const VkRenderingAttachmentInfo DepthAttachment{
        .sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO,
        .imageView = Map.View,
        .imageLayout = VK_IMAGE_LAYOUT_DEPTH_ATTACHMENT_OPTIMAL,
        .loadOp = bKeep ? VK_ATTACHMENT_LOAD_OP_LOAD : VK_ATTACHMENT_LOAD_OP_CLEAR,
        .storeOp = VK_ATTACHMENT_STORE_OP_STORE,
        .clearValue = {.depthStencil = {0.0f, 0}},
    };
    const VkRenderingInfo Rendering{.sType = VK_STRUCTURE_TYPE_RENDERING_INFO,
        .renderArea = Area,
        .layerCount = 1,
        .pDepthAttachment = &DepthAttachment};
    vkCmdBeginRendering(Commands, &Rendering);

    // Each cascade timed on its own, drawn into its tile within Area
    static constexpr const char* CascadeZones[MaxShadowCascades] = {
        "GPU.Shadows.0", "GPU.Shadows.1", "GPU.Shadows.2", "GPU.Shadows.3"};
    const int32 TileSide = static_cast<int32>(Shadows.Map->Extent.width) / 2;
    const int32 AreaRight = Area.offset.x + static_cast<int32>(Area.extent.width);
    const int32 AreaBottom = Area.offset.y + static_cast<int32>(Area.extent.height);
    for (int32 Cascade = 0; Cascade < Cascades.Num(); ++Cascade)
    {
        Frames.BeginZone(Commands, CascadeZones[FirstZone + Cascade]);
        const VkOffset2D Origin = GetTileOrigin(FirstTile + Cascade, TileSide);
        const VkViewport Viewport{static_cast<float>(Origin.x), static_cast<float>(Origin.y),
            static_cast<float>(Resolution), static_cast<float>(Resolution), 0.0f, 1.0f};
        const int32 Left = FMath::Max(Origin.x, Area.offset.x);
        const int32 Top = FMath::Max(Origin.y, Area.offset.y);
        const int32 Right = FMath::Min(Origin.x + Resolution, AreaRight);
        const int32 Bottom = FMath::Min(Origin.y + Resolution, AreaBottom);
        const VkRect2D Scissor{{Left, Top},
            {static_cast<uint32>(FMath::Max(Right - Left, 0)), static_cast<uint32>(FMath::Max(Bottom - Top, 0))}};
        vkCmdSetViewport(Commands, 0, 1, &Viewport);
        vkCmdSetScissor(Commands, 0, 1, &Scissor);
        const FShadowConstants Constants{
            .ViewProjection = Cascades[Cascade].ViewProjection,
            .Eye = Pass.Scene->View.Eye,
            .Unused = 0,
            .Primitives = Pass.Gpu->Primitives->Address,
            .Sections = Pass.Gpu->Sections->Address,
            .Visible = State.Visible[Pass.Slot]->Address,
            .Materials = Pass.Device->GetMaterialBuffer().Address,
        };
        Pass.Pipelines->PushConstants(Commands, &Constants, sizeof(Constants));

        // The cascade's draws follow the camera's and those of the views before it
        FVulkanSceneDraws::DrawBatches(Pass, (FirstView + Cascade) * Pass.Batches.Num(), EScenePipeline::Shadow);
        Frames.EndZone(Commands);
    }
    Frames.CountCascades(Cascades.Num());
    vkCmdEndRendering(Commands);
}

void FVulkanShadows::RecordKeptCascade(
    const FVulkanScenePass& Pass, const FVulkanShadowFrame& Shadows, int32 MovingView)
{
    // The still casters' map copied whole into the cascade's tile: the shared map is drawn by every view, so the tile
    // cannot keep it
    const VkCommandBuffer Commands = Pass.Commands;
    FVulkanImage& CachedMap = *Pass.State->CachedMap;
    FVulkanImage& Map = *Shadows.Map;
    const int32 Tile = Shadows.SharedCount;
    const uint32 Side = static_cast<uint32>(Shadows.Resolution);
    Pass.Frames->BeginZone(Commands, "GPU.Shadows.Copy");
    const VkOffset2D Origin = GetTileOrigin(Tile, static_cast<int32>(Map.Extent.width) / 2);
    const FGpuAccess Copied[] = {
        {.Image = &CachedMap, .Use = EGpuUse::TransferRead}, {.Image = &Map, .Use = EGpuUse::TransferWrite}};
    FVulkanBarriers::Use(Commands, Pass.Frame, Copied);
    const VkImageSubresourceLayers Layers{
        .aspectMask = VK_IMAGE_ASPECT_DEPTH_BIT, .mipLevel = 0, .baseArrayLayer = 0, .layerCount = 1};
    const VkImageCopy Region{.srcSubresource = Layers,
        .srcOffset = {0, 0, 0},
        .dstSubresource = Layers,
        .dstOffset = {Origin.x, Origin.y, 0},
        .extent = {Side, Side, 1}};
    vkCmdCopyImage(Commands, CachedMap.Image, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, Map.Image,
        VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &Region);
    Pass.Frames->EndZone(Commands);

    // Then the moving casters drawn over them, tested against their depth
    if (MovingView != IndexNone)
    {
        const TArrayView<const FShadowCascade> Kept(&Shadows.Cascades[Tile], 1);
        RecordCascades(Pass, Shadows, Kept, Tile, Tile, MovingView, Map, {Origin, {Side, Side}}, true);
    }
}

VkOffset2D FVulkanShadows::GetTileOrigin(int32 Tile, int32 TileSide)
{
    return {(Tile % 2) * TileSide, (Tile / 2) * TileSide};
}
