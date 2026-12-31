#include "Rendering/Libraries/LRenderViewsLibrary.h"

#include "Core/Modules/Objects/MRegistries.h"
#include "Rendering/Libraries/LDebugShapesLibrary.h"
#include "Rendering/Objects/MRenderer.h"
#include "Rendering/Registries/MRenderViewRegistry.h"
#include "World/Debug/Registries/MDebugCategoryRegistry.h"
#include "World/Debug/Subsystems/SDebugDrawSubsystem.h"
#include "World/Objects/MWorld.h"

// The false-color ramp, darkest first, one color per whole stop
static constexpr uint32 FalseColors[] = {
    0x1E0B2E, // crushed to black
    0x4B1D78, // -5
    0x2E3BB5, // -4
    0x2F78DE, // -3
    0x2AB0C8, // -2
    0x6F8F86, // -1
    0x4CB848, // middle gray
    0xE88EB0, // +1
    0xE6D04A, // +2
    0xF2892A, // +3
    0xDE3A2E, // +4
    0xFF9E9E, // +5
    0xFFFFFF, // clipped to white
};

// Complexity view colors by surface layers, from dark red at one to full past sixty-four
static constexpr FColor ComplexityRamp[] = {FColor(64, 20, 5, 255)};

// The mip level view's colors, from full size to the eighth level and smaller
static constexpr FColor MipRamp[] = {
    FColor::FromHex(0xE04848),
    FColor::FromHex(0xF08C2E),
    FColor::FromHex(0xE6D04A),
    FColor::FromHex(0x4CB848),
    FColor::FromHex(0x2AB0C8),
    FColor::FromHex(0x2F78DE),
    FColor::FromHex(0x6A4BD0),
    FColor::FromHex(0xB04FB0),
};
static constexpr FStringView MipLabels[] = {"0", "1", "2", "3", "4", "5", "6", "7+"};

// The cluster level view's labels: the full mesh, then each simpler level
static constexpr FStringView ClusterLevelLabels[] = {"Full", "1", "2", "3", "4", "5", "6", "7 and up"};

// The labels of the shadow level view: how wide a texel of each level is
static constexpr FStringView ShadowLevelLabels[] = {
    "1.25 mm", "2.5 mm", "5 mm", "1 cm", "2 cm", "4 cm", "8 cm", "16 cm"};

// The shadow update view's colors, one per state of a page
static constexpr FColor ShadowUpdateRamp[] = {
    FColor::FromHex(0x737373), FColor::FromHex(0x4CB848), FColor::FromHex(0xDE3A2E), FColor::FromHex(0xE8B321)};
static constexpr FStringView ShadowUpdateLabels[] = {"None", "Kept", "Drawn", "Not sharp yet"};

// The moved view's colors: what moved this step, and the gray of what stayed still
static constexpr FColor MovedRamp[] = {FColor::FromHex(0xF2332A), FColor::FromHex(0x737373)};
static constexpr FStringView MovedLabels[] = {"Moved", "Still"};

// The colors and labels of the uploaded view: sent this frame, then kept on the GPU
static constexpr FColor UploadedRamp[] = {FColor::FromHex(0xF29E4C), FColor::FromHex(0x737373)};
static constexpr FStringView UploadedLabels[] = {"Sent", "Kept"};

// The colors and labels of the occlusion view
static constexpr FColor OcclusionRamp[] = {FColor::FromHex(0x4C8DF2), FColor::FromHex(0xF29E4C)};
static constexpr FStringView OcclusionLabels[] = {"Seen last frame", "Found this frame"};

// The colors and labels of the light grid view: how many lights a cell has, then a cell with too many
static constexpr FColor LightCellRamp[] = {
    FColor::FromHex(0x4B1D78),
    FColor::FromHex(0x2F78DE),
    FColor::FromHex(0x2AB0C8),
    FColor::FromHex(0x4CB848),
    FColor::FromHex(0xE6D04A),
    FColor::FromHex(0xF08C2E),
    FColor::FromHex(0xE04848),
    FColor::FromHex(0xFFFFFF),
};
static constexpr FStringView LightCellLabels[] = {"1", "2-3", "4-7", "8-15", "16-31", "32-63", "64+", "Full"};

// The colors and labels of the cluster culling view, one per answer of the culling shader
static constexpr FColor ClusterCullRamp[] = {FColor::FromHex(0x4CB848), FColor::FromHex(0x2F78DE),
    FColor::FromHex(0xF08C2E), FColor::FromHex(0xDE3A2E)};
static constexpr FStringView ClusterCullLabels[] = {"Drawn", "Outside", "Facing away", "Hidden"};

// The labels of the view of how many pixels a cluster strays, in the light grid view's colors
static constexpr FStringView DetailErrorLabels[] = {"< 1/8", "1/8", "1/4", "1/2", "1", "2", "4 and more"};

// The labels of the view of how many pixels a frame moves things, in the light grid view's colors
static constexpr FStringView VelocityLabels[] = {"< 1/2", "1/2", "1", "2", "4", "8", "16 and more"};

// The colors and labels of the view of what smoothing kept of the frames before
static constexpr FColor HistoryRamp[] = {FColor::FromHex(0x4CB848), FColor::FromHex(0xE6D04A),
    FColor::FromHex(0xF08C2E), FColor::FromHex(0xDE3A2E)};
static constexpr FStringView HistoryLabels[] = {"All", "Nearly all", "Some", "None"};

// The colors and labels of the view of pixels that show something thin
static constexpr FColor ThinRamp[] = {FColor::FromHex(0x4CB848), FColor::FromHex(0xE6D04A), FColor::FromHex(0x737373)};
static constexpr FStringView ThinLabels[] = {"Keeps its past", "Weak mark", "Not thin"};

// The labels of the gust map: how fast the air moves at each color
static constexpr FStringView WindSpeedLabels[] = {"125 cm/s or less", "250 cm/s", "500 cm/s", "1000 cm/s", "2000 cm/s or more"};

// The color the shaders give pixels that a ramp has no color for: no texture, or past the shadows
static constexpr FColor NoValueColor = FColor::FromHex(0x737373);

// The layer counts the Complexity legend shows; the last stands for it and everything past it
static constexpr int32 ComplexityLegendLayers[] = {1, 2, 4, 8, 16, 32, 64};

// The color of the frozen culling frustum's lines
static constexpr FColor FrozenColor = FColor::FromHex(0x4FD1E6);

// The color the reach of lights is drawn in, and its bright part
static constexpr FColor RangeColor = FColor::FromHex(0xFFA64D);
static constexpr FColor BrightRangeColor = FColor::FromHex(0xFFE08A);

// The thickness of the lines of the reach and of its bright part, in pixels
static constexpr float RangeThickness = 1.5f;
static constexpr float BrightRangeThickness = 2.5f;

// How opaque a range's lines are where the scene hides them
static constexpr uint8 HiddenRangeAlpha = 80;

// The color of the mesh parts overlay and its legend of drawn parts
static constexpr FColor PartColor = FColor::FromHex(0x86A9F4);

// How far the frozen frustum's lines reach, in centimeters
static constexpr float FrozenDepth = 10000.0f;

void LRenderViewsLibrary::RegisterViews(MRegistries& Registries)
{
    AddMode(Registries, MRenderViewRegistry::Lit, 1);
    AddMode(Registries, MRenderViewRegistry::Unlit, 2);

    FRenderViewDesc Wireframe(FName::FromRuntime(WireframeMode), "Wireframe", FViewLook(EViewColor::Edge, ETonemapMode::Raw));
    Wireframe.Look.Surfaces = EViewSurfaces::Edges;
    AddMode(Registries, MoveTemp(Wireframe), 3);
    AddMode(Registries, FRenderViewDesc("lighting", "Lighting", FViewLook(EViewColor::Lighting, ETonemapMode::Lit)), 4);

    FRenderViewDesc Complexity("complexity", "Complexity", EViewColor::Step);
    Complexity.Look.Surfaces = EViewSurfaces::Layers;
    Complexity.Look.Ramp = ComplexityRamp;
    AddMode(Registries, MoveTemp(Complexity), 5);

    FRenderViewDesc Exposure("exposure", "Exposure False Color");
    Exposure.Look.Tonemap = ETonemapMode::FalseColor;
    AddMode(Registries, MoveTemp(Exposure));

    AddMode(Registries, FRenderViewDesc("draws", "Draws", EViewColor::Draws));
    AddMode(Registries, FRenderViewDesc("instances", "Instances", EViewColor::Instances));

    FRenderViewDesc Mips("mips", "Mip Levels", EViewColor::MipLevels);
    Mips.Look.Ramp = MipRamp;
    Mips.Labels = MipLabels;
    Mips.bNoValue = true;
    AddMode(Registries, MoveTemp(Mips));

    FRenderViewDesc ShadowLevels("shadow.levels", "Shadow Levels", EViewColor::ShadowLevels);
    ShadowLevels.Look.Ramp = MipRamp;
    ShadowLevels.Labels = ShadowLevelLabels;
    ShadowLevels.bNoValue = true;
    AddMode(Registries, MoveTemp(ShadowLevels));

    FRenderViewDesc ShadowPages("shadow.pages", "Shadow Pages", EViewColor::ShadowPages);
    ShadowPages.bNoValue = true;
    AddMode(Registries, MoveTemp(ShadowPages));

    FRenderViewDesc ShadowUpdates("shadow.updates", "Shadow Pages Drawn", EViewColor::ShadowUpdates);
    ShadowUpdates.Look.Ramp = ShadowUpdateRamp;
    ShadowUpdates.Labels = ShadowUpdateLabels;
    AddMode(Registries, MoveTemp(ShadowUpdates));

    FRenderViewDesc Moved("moved", "Moved", EViewColor::Moved);
    Moved.Look.Ramp = MovedRamp;
    Moved.Labels = MovedLabels;
    AddMode(Registries, MoveTemp(Moved));

    FRenderViewDesc Levels("clusterlevels", "Cluster Levels", EViewColor::ClusterLevels);
    Levels.Look.bClusters = true;
    Levels.Look.Ramp = MipRamp;
    Levels.Labels = ClusterLevelLabels;
    AddMode(Registries, MoveTemp(Levels));

    FRenderViewDesc LevelErrors("detailerror", "Pixels Astray", EViewColor::DetailError);
    LevelErrors.Look.bClusters = true;
    LevelErrors.Look.Ramp = LightCellRamp;
    LevelErrors.Labels = DetailErrorLabels;
    LevelErrors.bNoValue = true;
    AddMode(Registries, MoveTemp(LevelErrors));

    FRenderViewDesc Uploaded("uploaded", "Instances Uploaded", EViewColor::Uploaded);
    Uploaded.Look.Ramp = UploadedRamp;
    Uploaded.Labels = UploadedLabels;
    AddMode(Registries, MoveTemp(Uploaded));

    FRenderViewDesc Occlusion("occlusion", "Occlusion", EViewColor::Occlusion);
    Occlusion.Look.Ramp = OcclusionRamp;
    Occlusion.Labels = OcclusionLabels;
    AddMode(Registries, MoveTemp(Occlusion));

    FRenderViewDesc LightCells("lights.cells", "Lights per Cell", EViewColor::LightCells);
    LightCells.Look.Ramp = LightCellRamp;
    LightCells.Labels = LightCellLabels;
    LightCells.bNoValue = true;
    AddMode(Registries, MoveTemp(LightCells));

    FRenderViewDesc Clusters("clusters", "Clusters", EViewColor::Clusters);
    Clusters.Look.bClusters = true;
    Clusters.bNoValue = true;
    AddMode(Registries, MoveTemp(Clusters));

    FRenderViewDesc Blocks("clusterblocks", "Cluster Blocks", EViewColor::ClusterBlocks);
    Blocks.Look.bClusters = true;
    Blocks.bNoValue = true;
    AddMode(Registries, MoveTemp(Blocks));

    FRenderViewDesc ClusterCull("clustercull", "Cluster Culling", EViewColor::ClusterCull);
    ClusterCull.Look.bClusters = true;
    ClusterCull.Look.bCulledClusters = true;
    ClusterCull.Look.Ramp = ClusterCullRamp;
    ClusterCull.Labels = ClusterCullLabels;
    ClusterCull.bNoValue = true;
    AddMode(Registries, MoveTemp(ClusterCull));

    FRenderViewDesc Velocity("velocity", "Velocity", EViewColor::Velocity);
    Velocity.Look.Ramp = LightCellRamp;
    Velocity.Labels = VelocityLabels;
    Velocity.bNoValue = true;
    AddMode(Registries, MoveTemp(Velocity));

    AddMode(Registries, FRenderViewDesc("normals", "Normals", EViewColor::Normals));
    AddMode(Registries, FRenderViewDesc("groups", "Scene Groups", EViewColor::SceneGroups));

    FRenderViewDesc History("history", "Smoothing History");
    History.Look.Tonemap = ETonemapMode::Display;
    History.Look.Smoothing = ESmoothingView::History;
    History.Look.Ramp = HistoryRamp;
    History.Labels = HistoryLabels;
    AddMode(Registries, MoveTemp(History));

    FRenderViewDesc Thin("thin", "Thin Pixels");
    Thin.Look.Tonemap = ETonemapMode::Display;
    Thin.Look.Smoothing = ESmoothingView::Thin;
    Thin.Look.Ramp = ThinRamp;
    Thin.Labels = ThinLabels;
    AddMode(Registries, MoveTemp(Thin));

    FRenderViewDesc Overdraw("overdraw", "Overdraw", EViewColor::Step);
    Overdraw.Look.Surfaces = EViewSurfaces::Overdraw;
    Overdraw.Look.Ramp = ComplexityRamp;
    AddMode(Registries, MoveTemp(Overdraw));

    AddMode(Registries, FRenderViewDesc("triangles", "Triangles", EViewColor::Triangles));

    MDebugCategoryRegistry& Categories = Registries.GetRegistry<MDebugCategoryRegistry>();
    Categories.Register(
        FDebugCategory(FName::FromRuntime(ProbeCategory), "Brightness Probe", "Rendering", FColor::FromHex(0xE6D04A)));
    Categories.Register(FDebugCategory(FName::FromRuntime(RangesCategory), "Light Ranges", "Rendering", RangeColor));
    Categories.Register(FDebugCategory(FName::FromRuntime(PixelCategory), "Magnified Pixel", "Rendering", FColor::White()));
    Categories.Register(FDebugCategory(FName::FromRuntime(FreezeCategory), "Frozen Culling", "Rendering", FrozenColor));

    FDebugCategory Parts(FName::FromRuntime(PartsCategory), "Mesh Parts", "Rendering", PartColor);
    Parts.Legend.Add(FDebugLegendEntry(PartColor, "Drawn, a color each"));
    Parts.Legend.Add(FDebugLegendEntry(MissingPartColor, "Not in its mesh"));
    Parts.Legend.Add(FDebugLegendEntry(UndrawnPartColor, "Drawn by no entity"));
    Categories.Register(MoveTemp(Parts));

    Categories.Register(
        FDebugCategory(FName::FromRuntime(TexturesCategory), "Resident Textures", "Rendering", FColor::FromHex(0xC2A6F4)));

    FDebugCategory Arrows(FName::FromRuntime(WindArrowsCategory), "Wind Arrows", "Wind", WindColor);
    Arrows.Legend.Add(FDebugLegendEntry(WindColor, "The wind over the level"));
    Arrows.Legend.Add(FDebugLegendEntry(WindSourceColor, "Moved by a Wind Source"));
    Categories.Register(MoveTemp(Arrows));

    FDebugCategory Gusts(FName::FromRuntime(WindGustsCategory), "Gust Map", "Wind", WindSpeedColors[1]);
    for (int32 Index = 0; Index < TArrayView<const FColor>(WindSpeedColors).Num(); ++Index)
    {
        Gusts.Legend.Add(FDebugLegendEntry(WindSpeedColors[Index], WindSpeedLabels[Index]));
    }
    Categories.Register(MoveTemp(Gusts));
    Categories.Register(FDebugCategory(FName::FromRuntime(WindPushesCategory), "Pushed Plants", "Wind", PushColor));
}

void LRenderViewsLibrary::AddMode(MRegistries& Registries, FRenderViewDesc Desc, int32 MenuOrder)
{
    ENGINE_CHECKF(Desc.Labels.Num() <= Desc.Look.Ramp.Num(),
        "The view mode '{}' has {} labels but only {} colors. Give each label its color in the ramp.", Desc.Label,
        Desc.Labels.Num(), Desc.Look.Ramp.Num());
    FDebugCategory Category(Desc.Name, Desc.Label, MRenderViewRegistry::Group);
    Category.bMode = true;
    Category.MenuOrder = MenuOrder;
    Category.Legend = GetLegend(Desc);
    Registries.GetRegistry<MDebugCategoryRegistry>().Register(MoveTemp(Category));
    Registries.GetRegistry<MRenderViewRegistry>().Register(MoveTemp(Desc));
}

TArray<FDebugLegendEntry> LRenderViewsLibrary::GetLegend(const FRenderViewDesc& Mode)
{
    TArray<FDebugLegendEntry> Legend;
    if (Mode.Look.Tonemap == ETonemapMode::FalseColor)
    {
        // A swatch per whole stop; the ends stand for everything past them
        for (int32 Stop = LowestStop - 1; Stop <= HighestStop + 1; ++Stop)
        {
            Legend.Add(FDebugLegendEntry(GetFalseColor(Stop), GetStopLabel(Stop)));
        }
    }
    if (Mode.Look.HasLayers())
    {
        const TArrayView<const int32> AllLayers(ComplexityLegendLayers);
        for (const int32 Layers : AllLayers)
        {
            const bool bLast = Layers == AllLayers[AllLayers.Num() - 1];
            const FString Label = bLast ? FString::Format("{}+", Layers) : FString::Format("{}", Layers);
            Legend.Add(FDebugLegendEntry(GetComplexityColor(Layers), Label));
        }
    }
    for (int32 Index = 0; Index < Mode.Labels.Num(); ++Index)
    {
        Legend.Add(FDebugLegendEntry(Mode.Look.Ramp[Index], Mode.Labels[Index]));
    }
    if (Mode.bNoValue)
    {
        Legend.Add(FDebugLegendEntry(NoValueColor, "None"));
    }
    return Legend;
}

FRenderWindView LRenderViewsLibrary::GetWindView(const SDebugDrawSubsystem* Debug)
{
    FRenderWindView Shown;
    if (Debug != nullptr)
    {
        Shown.bArrows = Debug->IsShown(WindArrowsCategory);
        Shown.bGusts = Debug->IsShown(WindGustsCategory);
        Shown.bPushes = Debug->IsShown(WindPushesCategory);
    }
    return Shown;
}

void LRenderViewsLibrary::FreezeCulling(const SDebugDrawSubsystem* Debug, const MWorld& World, FVector2 ViewportSize, FSceneView& View,
    TOptional<FFrozenCulling>& Frozen)
{
    // A frozen view belongs to its world: another world shown in its place freezes anew
    const bool bFrozen = Debug != nullptr && Debug->IsShown(FreezeCategory);
    if (!bFrozen || (Frozen.IsSet() && Frozen.GetValue().World != World.GetSerial()))
    {
        Frozen.Reset();
    }
    if (!bFrozen)
    {
        return;
    }
    if (!Frozen.IsSet())
    {
        // The frustum's corners: from the near plane with perspective, from behind the eye without
        const float Depths[2] = {View.IsPerspective() ? LMathLibrary::Max(View.NearClip, 0.01f) : -FrozenDepth, FrozenDepth};
        const FVector Forward = View.Rotation.RotateVector(FVector::Forward());
        const FVector Right = View.Rotation.RotateVector(FVector::Right());
        const FVector Up = View.Rotation.RotateVector(FVector::Up());
        const float Signs[4][2] = {{-1.0f, 1.0f}, {1.0f, 1.0f}, {1.0f, -1.0f}, {-1.0f, -1.0f}};
        FFrozenCulling& Kept = Frozen.Emplace();
        Kept.ViewProjection = View.GetViewProjection(ViewportSize);
        Kept.Eye = World.ToUniverse(View.Eye);
        Kept.World = World.GetSerial();
        for (int32 Side = 0; Side < 2; ++Side)
        {
            const FVector2 Half = View.GetShownSize(ViewportSize, Depths[Side]) * 0.5f;
            for (int32 Corner = 0; Corner < 4; ++Corner)
            {
                Kept.Corners[Side * 4 + Corner] =
                    Forward * Depths[Side] + Right * (Half.X * Signs[Corner][0]) + Up * (Half.Y * Signs[Corner][1]);
            }
        }
    }
    View.CullViewProjection = Frozen.GetValue().ViewProjection;
    View.CullEyeOffset = View.Eye - World.FromUniverse(Frozen.GetValue().Eye);
}

void LRenderViewsLibrary::DrawFrozenCulling(const TOptional<FFrozenCulling>& Frozen, const MWorld& World, MRenderer& Renderer)
{
    if (!Frozen.IsSet())
    {
        return;
    }
    const FVector Eye = World.FromUniverse(Frozen.GetValue().Eye);
    const TStaticArray<FVector, 8>& Corners = Frozen.GetValue().Corners;
    for (int32 Corner = 0; Corner < 4; ++Corner)
    {
        const int32 Next = (Corner + 1) % 4;
        Renderer.DrawLine3D(Eye + Corners[Corner], Eye + Corners[Next], FrozenColor, 2.0f, EDepthTest::OnTop);
        Renderer.DrawLine3D(Eye + Corners[4 + Corner], Eye + Corners[4 + Next], FrozenColor, 2.0f, EDepthTest::OnTop);
        Renderer.DrawLine3D(Eye + Corners[Corner], Eye + Corners[4 + Corner], FrozenColor, 2.0f, EDepthTest::OnTop);
    }
}

void LRenderViewsLibrary::DrawFlatLightRange(MRenderer& Renderer, const FScenePlane& Plane, const FRenderLight& Light)
{
    // Where it ends and where it is still bright, whole around or as wide as the cone
    const bool bCone = Light.CosOuter >= -1.0f;
    const FVector2 Way = Plane.ToPlane(Light.Direction);
    const FVector2 Center = Plane.ToPlane(Light.Position);
    const float Middle = LMathLibrary::Atan2(Way.Y, Way.X);
    const auto DrawArc = [&](float Radius, float CosHalf, FColor Color)
    {
        static constexpr int32 Pieces = 48;
        const float Half = bCone ? LMathLibrary::Acos(CosHalf) : LMathLibrary::Pi;
        TArray<FVector2> Points;
        for (int32 Piece = 0; Piece <= Pieces; ++Piece)
        {
            Points.Add(Center + FVector2::FromAngle(Middle - Half + 2.0f * Half * static_cast<float>(Piece) / Pieces) * Radius);
        }
        if (bCone)
        {
            Points.Add(Center);
            Points.Add(Points[0]);
        }
        FDebugShape Line;
        Line.Type = EDebugShape::Line;
        Line.Color = Color;
        for (int32 Point = 0; Point + 1 < Points.Num(); ++Point)
        {
            Line.From = Plane.FromPlane(Points[Point]);
            Line.To = Plane.FromPlane(Points[Point + 1]);
            LDebugShapesLibrary::Draw(Renderer, Plane, Line);
        }
    };
    DrawArc(Light.Range, Light.CosOuter, RangeColor);
    DrawArc(GetBrightRange(Light, BrightLux), Light.CosInner, BrightRangeColor);
}

void LRenderViewsLibrary::DrawLightRange(MRenderer& Renderer, const FRenderLight& Light)
{
    const float Range = Light.Range;
    const float Bright = GetBrightRange(Light, BrightLux);

    // Two directions across the axis, square to it and to each other
    const FVector Axis = Light.Direction.GetSafeNormal();
    const FVector Side =
        FVector::CrossProduct(Axis, LMathLibrary::Abs(Axis.Z) < 0.9f ? FVector::Up() : FVector::Forward()).GetSafeNormal();
    const FVector Across = FVector::CrossProduct(Axis, Side);

    // A point light: three circles where it ends, and three where it is still bright
    if (Light.CosOuter < -1.0f)
    {
        const FVector Planes[3][2] = {{Axis, Side}, {Axis, Across}, {Side, Across}};
        for (const auto& Plane : Planes)
        {
            DrawCircle(Renderer, Light.Position, Plane[0], Plane[1], Range, RangeColor, RangeThickness);
            DrawCircle(Renderer, Light.Position, Plane[0], Plane[1], Bright, BrightRangeColor, BrightRangeThickness);
        }
        return;
    }

    // A spot light: the outer cone to where it ends, and the inner cone to where it is still bright
    const float CosOuter = LMathLibrary::Max(Light.CosOuter, 0.0f);
    const float CosInner = Light.CosInner;
    const float SinOuter = LMathLibrary::Sqrt(1.0f - CosOuter * CosOuter);
    const float SinInner = LMathLibrary::Sqrt(1.0f - CosInner * CosInner);
    DrawCircle(Renderer, Light.Position + Axis * (Range * CosOuter), Side, Across, Range * SinOuter, RangeColor, RangeThickness);
    DrawCircle(Renderer, Light.Position + Axis * (Bright * CosInner), Side, Across, Bright * SinInner, BrightRangeColor,
        BrightRangeThickness);
    const FVector Corners[4] = {Side, Across, -Side, -Across};
    for (const FVector& Corner : Corners)
    {
        DrawRangeLine(Renderer, Light.Position, Light.Position + (Axis * CosOuter + Corner * SinOuter) * Range, RangeColor, RangeThickness);
        DrawRangeLine(Renderer, Light.Position, Light.Position + (Axis * CosInner + Corner * SinInner) * Bright, BrightRangeColor,
            BrightRangeThickness);
    }
}

float LRenderViewsLibrary::GetBrightRange(const FRenderLight& Light, float Lux)
{
    // The shader's falloff: inverse square, faded to zero at the range; it only falls, so halving finds it
    const float Candela = LMathLibrary::Max(Light.Intensity.R, LMathLibrary::Max(Light.Intensity.G, Light.Intensity.B));
    const auto Illuminance = [&Light, Candela](float Distance)
    {
        const float Distance2 = LMathLibrary::Max(Distance * Distance, 1.0f);
        const float Ratio2 = Distance2 / (Light.Range * Light.Range);
        const float Window = LMathLibrary::Clamp(1.0f - Ratio2 * Ratio2, 0.0f, 1.0f);
        return Candela * (10000.0f / Distance2) * Window * Window;
    };
    float Near = 0.0f;
    float Far = Light.Range;
    for (int32 Step = 0; Step < 24; ++Step)
    {
        const float Middle = (Near + Far) * 0.5f;
        (Illuminance(Middle) >= Lux ? Near : Far) = Middle;
    }
    return Near;
}

void LRenderViewsLibrary::DrawCircle(MRenderer& Renderer, const FVector& Center, const FVector& A, const FVector& B,
    float Radius, FColor Color, float Thickness)
{
    static constexpr int32 Segments = 48;
    const TArray<FVector2> Ring = LDebugShapesLibrary::GetCirclePoints(Segments);
    for (int32 Index = 0; Index + 1 < Ring.Num(); ++Index)
    {
        const FVector From = Center + (A * Ring[Index].X + B * Ring[Index].Y) * Radius;
        const FVector To = Center + (A * Ring[Index + 1].X + B * Ring[Index + 1].Y) * Radius;
        DrawRangeLine(Renderer, From, To, Color, Thickness);
    }
}

void LRenderViewsLibrary::DrawRangeLine(MRenderer& Renderer, const FVector& From, const FVector& To, FColor Color, float Thickness)
{
    // Faint where walls hide it, so a range is seen through them; full where it is in the open
    Renderer.DrawLine3D(From, To, Color.WithAlpha(HiddenRangeAlpha), 1.0f, EDepthTest::OnTop);
    Renderer.DrawLine3D(From, To, Color, Thickness);
}

TStaticArray<FPlane, 6> LRenderViewsLibrary::GetCullPlanes(const FSceneView& View, const FMatrix44& ViewProjection)
{
    if (!View.CullViewProjection.IsSet())
    {
        return ViewProjection.GetViewPlanes();
    }

    // The frozen planes are relative to the frozen eye, not this one
    TStaticArray<FPlane, 6> Planes = View.CullViewProjection.GetValue().GetViewPlanes();
    for (FPlane& Plane : Planes)
    {
        Plane.Distance = Plane.GetDistance(View.CullEyeOffset);
    }
    return Planes;
}

FColor LRenderViewsLibrary::GetHashColor(uint32 Value)
{
    // A 32-bit integer hash; values count from one, so zero is not the darkest gray
    uint32 Hash = (Value + 1) * 0x9E3779B9u;
    Hash ^= Hash >> 16;
    Hash *= 0x7FEB352Du;
    Hash ^= Hash >> 15;
    const auto Channel = [Hash](int32 Shift)
    {
        return static_cast<uint8>(64 + ((Hash >> Shift) & 0xFF) * 191 / 255);
    };
    return FColor(Channel(8), Channel(16), Channel(24), 255);
}

FColor LRenderViewsLibrary::GetBackground(const FViewLook& Look, FColor Usual)
{
    return Look.HasLayers() ? FColor::Black() : Usual;
}

FColor LRenderViewsLibrary::GetComplexityColor(int32 Layers)
{
    const FColor Step = ComplexityRamp[0];
    const auto Add = [Layers](uint8 Channel)
    {
        return static_cast<uint8>(LMathLibrary::Min(static_cast<int32>(Channel) * LMathLibrary::Max(Layers, 0), 255));
    };
    return FColor(Add(Step.R), Add(Step.G), Add(Step.B), 255);
}

FColor LRenderViewsLibrary::GetFalseColor(int32 Stop)
{
    const int32 Index = LMathLibrary::Clamp(Stop, LowestStop - 1, HighestStop + 1) - (LowestStop - 1);
    return FColor::FromHex(FalseColors[Index]);
}

FString LRenderViewsLibrary::GetStopLabel(int32 Stop)
{
    if (Stop < LowestStop)
    {
        return "<";
    }
    if (Stop > HighestStop)
    {
        return ">";
    }
    return Stop == 0 ? FString("0") : FString::Format("{:+d}", Stop);
}

FString LRenderViewsLibrary::Describe(const FLightProbe& Probe)
{
    return FString::Format("{:.4g} nits  EV {:.1f}  {:+.1f} stops", Probe.Luminance, Probe.Ev100, Probe.Stops);
}
