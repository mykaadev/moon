#include "Rendering/Library/FRenderViews.h"

#include "Debug/MDebugDraw.h"
#include "Rendering/Library/FShadowCascades.h"
#include "Rendering/MRenderer.h"
#include "World/MWorld.h"

#include <iterator>

// The false-color ramp, darkest first: one color below LowestStop, one per whole stop, one above
// HighestStop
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

// What each layer of surface adds to a pixel in Complexity, in display space: one layer is dark
// red, four are red, eight orange, sixteen yellow, and past sixty-four every channel is full
static constexpr FColor ComplexityRamp[] = {{64, 20, 5, 255}};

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

// The level of detail view's labels, in the mip level view's colors: the full mesh, then each simpler level
static constexpr FStringView LodLabels[] = {"Full", "1", "2", "3", "4", "5", "6", "7"};

// The shadow cascade view's colors, from the nearest cascade
static constexpr FColor CascadeRamp[] = {FColor::FromHex(0xDE3A2E), FColor::FromHex(0x4CB848), FColor::FromHex(0x2F78DE), FColor::FromHex(0xE6D04A)};
static constexpr FStringView CascadeLabels[] = {"1", "2", "3", "4"};

// The shadow region view's colors: past the shadows, drawn every frame, kept, drawn again this frame, and a caster moving lately
static constexpr FColor RegionRamp[] = {FColor::FromHex(0x737373), FColor::FromHex(0x2F78DE), FColor::FromHex(0x4CB848), FColor::FromHex(0xDE3A2E), FColor::FromHex(0xE8B321)};
static constexpr FStringView RegionLabels[] = {"None", "Every frame", "Kept", "Redrawn", "Moving caster"};

// The moved view's colors: what moved this step, and the gray of what stayed still, which really follows each surface's brightness
static constexpr FColor MovedRamp[] = {FColor::FromHex(0xF2332A), FColor::FromHex(0x737373)};
static constexpr FStringView MovedLabels[] = {"Moved", "Still"};

// The colors and labels of the uploaded view: sent this frame, then kept on the GPU
static constexpr FColor UploadedRamp[] = {FColor::FromHex(0xF29E4C), FColor::FromHex(0x737373)};
static constexpr FStringView UploadedLabels[] = {"Sent", "Kept"};

// The colors and labels of the occlusion view: drawn because the camera saw it last frame, then found by the second test
static constexpr FColor OcclusionRamp[] = {FColor::FromHex(0x4C8DF2), FColor::FromHex(0xF29E4C)};
static constexpr FStringView OcclusionLabels[] = {"Seen last frame", "Found this frame"};

// The color the shaders give pixels that a ramp has no color for: no texture, or past the shadows
static constexpr FColor NoValueColor = FColor::FromHex(0x737373);

// The layer counts the Complexity legend shows; the last stands for it and everything past it
static constexpr int32 ComplexityLegendLayers[] = {1, 2, 4, 8, 16, 32, 64};

// The color of the frozen culling frustum's lines
static constexpr FColor FrozenColor = FColor::FromHex(0x4FD1E6);

// The color the reach of lights is drawn in
static constexpr FColor RangeColor = FColor::FromHex(0xF29E4C);

// How far the frozen frustum's lines reach, in centimeters: a view with perspective sees without end, and one without sees both ways around its eye
static constexpr float FrozenDepth = 10000.0f;

// The menu group of the modes
static constexpr FStringView ModeGroup = "View Mode";

const FRenderViews::FModeView FRenderViews::Modes[] = {
    {.Name = LitMode, .Label = "Lit", .ViewMode = ESceneViewMode::Lit},
    {.Name = "unlit", .Label = "Unlit", .ViewMode = ESceneViewMode::Unlit},
    {.Name = WireframeMode, .Label = "Wireframe", .ViewMode = ESceneViewMode::Wireframe},
    {.Name = "lighting", .Label = "Lighting", .ViewMode = ESceneViewMode::Lighting},
    {.Name = "complexity", .Label = "Complexity", .ViewMode = ESceneViewMode::Complexity, .Colors = ComplexityRamp},
    {.Name = "exposure", .Label = "Exposure False Color", .ViewMode = ESceneViewMode::ExposureFalseColor},
    {.Name = "draws", .Label = "Draws", .ViewMode = ESceneViewMode::Draws},
    {.Name = "instances", .Label = "Instances", .ViewMode = ESceneViewMode::Instances},
    {.Name = "mips", .Label = "Mip Levels", .ViewMode = ESceneViewMode::MipLevels, .Colors = MipRamp, .Labels = MipLabels, .bNoValue = true},
    {.Name = "cascades", .Label = "Shadow Cascades", .ViewMode = ESceneViewMode::ShadowCascades, .Colors = CascadeRamp, .Labels = CascadeLabels, .bNoValue = true},
    {.Name = "shadow.regions", .Label = "Shadow Regions Redrawn", .ViewMode = ESceneViewMode::ShadowRegions, .Colors = RegionRamp, .Labels = RegionLabels},
    {.Name = "moved", .Label = "Moved", .ViewMode = ESceneViewMode::Moved, .Colors = MovedRamp, .Labels = MovedLabels},
    {.Name = "lod", .Label = "Levels of Detail", .ViewMode = ESceneViewMode::Lod, .Colors = MipRamp, .Labels = LodLabels},
    {.Name = "uploaded", .Label = "Instances Uploaded", .ViewMode = ESceneViewMode::Uploaded, .Colors = UploadedRamp, .Labels = UploadedLabels},
    {.Name = "occlusion", .Label = "Occlusion", .ViewMode = ESceneViewMode::Occlusion, .Colors = OcclusionRamp, .Labels = OcclusionLabels},
};

void FRenderViews::AddViews(MDebugDraw& Debug)
{
    for (const FModeView& Mode : Modes)
    {
        FDebugCategory Category{.Name = FString(Mode.Name), .Label = FString(Mode.Label), .Group = FString(ModeGroup), .bMode = true};
        if (Mode.ViewMode == ESceneViewMode::ExposureFalseColor)
        {
            // A swatch per whole stop; the ends stand for everything past them
            for (int32 Stop = LowestStop - 1; Stop <= HighestStop + 1; ++Stop)
            {
                const FString Label = Stop < LowestStop ? FString("<") : Stop > HighestStop ? FString(">")
                    : Stop == 0                                                             ? FString("0")
                                                                                            : FString::Format("{:+d}", Stop);
                Category.Legend.Add({.Color = GetFalseColor(Stop), .Label = Label});
            }
        }
        if (Mode.ViewMode == ESceneViewMode::Complexity)
        {
            for (const int32 Layers : ComplexityLegendLayers)
            {
                const bool bLast = Layers == ComplexityLegendLayers[std::size(ComplexityLegendLayers) - 1];
                Category.Legend.Add({.Color = GetComplexityColor(Layers), .Label = bLast ? FString::Format("{}+", Layers) : FString::Format("{}", Layers)});
            }
        }
        for (int32 Index = 0; Index < Mode.Labels.Num(); ++Index)
        {
            Category.Legend.Add({.Color = Mode.Colors[Index], .Label = FString(Mode.Labels[Index])});
        }
        if (Mode.bNoValue)
        {
            Category.Legend.Add({.Color = NoValueColor, .Label = "None"});
        }
        Debug.AddCategory(Category);
    }
    Debug.AddCategory({.Name = FString(ProbeCategory), .Label = "Brightness Probe", .Group = "Light", .Color = FColor::FromHex(0xE6D04A)});
    Debug.AddCategory({.Name = FString(RangesCategory), .Label = "Light Ranges", .Group = "Light", .Color = RangeColor});
    Debug.AddCategory({.Name = FString(FreezeCategory), .Label = "Frozen Culling", .Group = "Rendering", .Color = FrozenColor});
    Debug.AddCategory({.Name = FString(VolumesCategory), .Label = "Cascade Volumes", .Group = "Rendering", .Color = CascadeRamp[0]});
}

void FRenderViews::FreezeCulling(const MDebugDraw* Debug, const MWorld& World, FVector2 ViewportSize, FSceneView& View, TOptional<FFrozenCulling>& Frozen)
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
        // The frustum's corners: with perspective from the near plane out, without from behind the eye to as far in front
        const bool bPerspective = View.Projection == ECameraProjection::Perspective;
        const float Depths[2] = {bPerspective ? FMath::Max(View.NearClip, 0.01f) : -FrozenDepth, FrozenDepth};
        const FVector Forward = View.Rotation.RotateVector(FVector::Forward());
        const FVector Right = View.Rotation.RotateVector(FVector::Right());
        const FVector Up = View.Rotation.RotateVector(FVector::Up());
        const float Signs[4][2] = {{-1.0f, 1.0f}, {1.0f, 1.0f}, {1.0f, -1.0f}, {-1.0f, -1.0f}};
        FFrozenCulling& Kept = Frozen.Emplace();
        Kept.ViewProjection = MRenderer::GetViewProjection(View, ViewportSize);
        Kept.Eye = World.ToUniverse(View.Eye);
        Kept.World = World.GetSerial();
        for (int32 Side = 0; Side < 2; ++Side)
        {
            const FVector2 Half = MRenderer::GetShownSize(View, ViewportSize, Depths[Side]) * 0.5f;
            for (int32 Corner = 0; Corner < 4; ++Corner)
            {
                Kept.Corners[Side * 4 + Corner] = Forward * Depths[Side] + Right * (Half.X * Signs[Corner][0]) + Up * (Half.Y * Signs[Corner][1]);
            }
        }
    }
    View.CullViewProjection = Frozen.GetValue().ViewProjection;
    View.CullEyeOffset = View.Eye - World.FromUniverse(Frozen.GetValue().Eye);
}

void FRenderViews::DrawFrozenCulling(const TOptional<FFrozenCulling>& Frozen, const MWorld& World, MRenderer& Renderer)
{
    if (!Frozen.IsSet())
    {
        return;
    }
    const FVector Eye = World.FromUniverse(Frozen.GetValue().Eye);
    const FVector(&Corners)[8] = Frozen.GetValue().Corners;
    for (int32 Corner = 0; Corner < 4; ++Corner)
    {
        const int32 Next = (Corner + 1) % 4;
        Renderer.DrawLine3D(Eye + Corners[Corner], Eye + Corners[Next], FrozenColor, 2.0f, EDepthTest::OnTop);
        Renderer.DrawLine3D(Eye + Corners[4 + Corner], Eye + Corners[4 + Next], FrozenColor, 2.0f, EDepthTest::OnTop);
        Renderer.DrawLine3D(Eye + Corners[Corner], Eye + Corners[4 + Corner], FrozenColor, 2.0f, EDepthTest::OnTop);
    }
}

void FRenderViews::DrawCascadeVolumes(MRenderer& Renderer, const FSceneView& View)
{
    // Only a view with perspective culls casters by its parts; the kept far cascade, when there is one, keeps its whole box
    const FVector2 Size = Renderer.GetOutputSize();
    if (View.Projection != ECameraProjection::Perspective || Size.X <= 0.0f || Size.Y <= 0.0f)
    {
        return;
    }
    const float Aspect = Size.X / Size.Y;
    const bool bCacheFar = Renderer.IsShadowCacheOn() && FShadowCascades::BuildCached(View, Aspect).bCached;
    const TArray<FShadowCascade> Cascades = FShadowCascades::Build(View, Aspect, bCacheFar);
    const FVector TowardSun = -FShadowCascades::GetSunDirection(View, bCacheFar);
    for (int32 Index = 0; Index < FMath::Min(Cascades.Num(), static_cast<int32>(std::size(CascadeRamp))); ++Index)
    {
        if (Cascades[Index].bCached)
        {
            continue;
        }
        const float Near = Index >= 2 ? Cascades[Index - 2].SplitDistance : FMath::Max(View.NearClip, 1.0f);
        FVector Corners[8];
        FShadowCascades::GetSliceCorners(View, Aspect, Near, Cascades[Index].SplitDistance, Corners);
        const FColor Color = CascadeRamp[Index];
        const FVector Ray = TowardSun * (2.0f * Cascades[Index].HalfWidth);
        for (int32 Corner = 0; Corner < 8; ++Corner)
        {
            // Each edge once, from the corner whose bit along it is clear
            for (int32 Axis = 0; Axis < 3; ++Axis)
            {
                if ((Corner & (1 << Axis)) == 0)
                {
                    Renderer.DrawLine3D(View.Eye + Corners[Corner], View.Eye + Corners[Corner | (1 << Axis)], Color, 2.0f, EDepthTest::OnTop);
                }
            }
            Renderer.DrawLine3D(View.Eye + Corners[Corner], View.Eye + Corners[Corner] + Ray, Color, 1.0f, EDepthTest::OnTop);
        }
    }
}

void FRenderViews::DrawLightRange(MRenderer& Renderer, const FRenderLight& Light)
{
    const float Range = Light.Range;

    // Two directions across the axis, square to it and to each other
    const FVector Axis = Light.Direction.GetSafeNormal();
    const FVector Side = FVector::CrossProduct(Axis, FMath::Abs(Axis.Z) < 0.9f ? FVector::Up() : FVector::Forward()).GetSafeNormal();
    const FVector Across = FVector::CrossProduct(Axis, Side);

    // A point light: three circles of its ball
    if (Light.CosOuter < -1.0f)
    {
        DrawCircle(Renderer, Light.Position, Axis, Side, Range);
        DrawCircle(Renderer, Light.Position, Axis, Across, Range);
        DrawCircle(Renderer, Light.Position, Side, Across, Range);
        return;
    }

    // A spot light: the rim of each cone where it meets the range, and four lines out to the outer rim
    const float CosOuter = FMath::Max(Light.CosOuter, 0.0f);
    const float CosInner = Light.CosInner;
    const float SinOuter = FMath::Sqrt(1.0f - CosOuter * CosOuter);
    const float SinInner = FMath::Sqrt(1.0f - CosInner * CosInner);
    DrawCircle(Renderer, Light.Position + Axis * (Range * CosOuter), Side, Across, Range * SinOuter);
    DrawCircle(Renderer, Light.Position + Axis * (Range * CosInner), Side, Across, Range * SinInner);
    const FVector Rim = Light.Position + Axis * (Range * CosOuter);
    const FVector Corners[4] = {Side, Across, -Side, -Across};
    for (const FVector& Corner : Corners)
    {
        Renderer.DrawLine3D(Light.Position, Rim + Corner * (Range * SinOuter), RangeColor);
    }
}

void FRenderViews::DrawCircle(MRenderer& Renderer, const FVector& Center, const FVector& A, const FVector& B, float Radius)
{
    static constexpr int32 Segments = 32;
    FVector Previous = Center + A * Radius;
    for (int32 Index = 1; Index <= Segments; ++Index)
    {
        const float Angle = 2.0f * FMath::Pi * static_cast<float>(Index) / static_cast<float>(Segments);
        const FVector Point = Center + (A * FMath::Cos(Angle) + B * FMath::Sin(Angle)) * Radius;
        Renderer.DrawLine3D(Previous, Point, RangeColor);
        Previous = Point;
    }
}

void FRenderViews::GetCullPlanes(const FSceneView& View, const FMatrix44& ViewProjection, float (&OutPlanes)[6][4])
{
    if (!View.CullViewProjection.IsSet())
    {
        ViewProjection.GetViewPlanes(OutPlanes);
        return;
    }

    // The frozen planes are relative to the frozen eye; a point relative to this eye is CullEyeOffset more from it
    View.CullViewProjection.GetValue().GetViewPlanes(OutPlanes);
    const FVector& Offset = View.CullEyeOffset;
    for (float (&Plane)[4] : OutPlanes)
    {
        Plane[3] += Plane[0] * Offset.X + Plane[1] * Offset.Y + Plane[2] * Offset.Z;
    }
}

ESceneViewMode FRenderViews::FindMode(FStringView Mode)
{
    for (const FModeView& Known : Modes)
    {
        if (Known.Name.Equals(Mode, ECaseSensitivity::Insensitive))
        {
            return Known.ViewMode;
        }
    }
    return ESceneViewMode::Lit;
}

TArrayView<const FColor> FRenderViews::GetRamp(ESceneViewMode Mode)
{
    for (const FModeView& Known : Modes)
    {
        if (Known.ViewMode == Mode)
        {
            return Known.Colors;
        }
    }
    return {};
}

FColor FRenderViews::GetHashColor(uint32 Value)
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
    return {Channel(8), Channel(16), Channel(24), 255};
}

bool FRenderViews::HasSceneLight(ESceneViewMode Mode)
{
    return Mode == ESceneViewMode::Lit || Mode == ESceneViewMode::Lighting || Mode == ESceneViewMode::ExposureFalseColor;
}

FColor FRenderViews::GetBackground(ESceneViewMode Mode, FColor Usual)
{
    return Mode == ESceneViewMode::Complexity ? FColor::Black() : Usual;
}

FColor FRenderViews::GetComplexityColor(int32 Layers)
{
    const FColor Step = ComplexityRamp[0];
    const auto Add = [Layers](uint8 Channel)
    {
        return static_cast<uint8>(FMath::Min(static_cast<int32>(Channel) * FMath::Max(Layers, 0), 255));
    };
    return {Add(Step.R), Add(Step.G), Add(Step.B), 255};
}

FColor FRenderViews::GetFalseColor(int32 Stop)
{
    const int32 Index = FMath::Clamp(Stop, LowestStop - 1, HighestStop + 1) - (LowestStop - 1);
    return FColor::FromHex(FalseColors[Index]);
}

FString FRenderViews::Describe(const FLightProbe& Probe)
{
    return FString::Format("{:.4g} nits  EV {:.1f}  {:+.1f} stops", Probe.Luminance, Probe.Ev100, Probe.Stops);
}
