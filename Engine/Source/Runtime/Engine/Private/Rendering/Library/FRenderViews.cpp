#include "Rendering/Library/FRenderViews.h"

#include "Debug/MDebugDraw.h"
#include "Rendering/MRenderer.h"
#include "World/MWorld.h"

#include <cmath>

// The false-color ramp, darkest first: one color below LowestStop, one per whole stop, one above
// HighestStop. The tonemap shader draws the same colors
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

// The shadow cascade view's colors, from the nearest cascade
static constexpr FColor CascadeRamp[] = {FColor::FromHex(0xDE3A2E), FColor::FromHex(0x4CB848), FColor::FromHex(0x2F78DE), FColor::FromHex(0xE6D04A)};
static constexpr FStringView CascadeLabels[] = {"1", "2", "3", "4"};

// The shadow region view's colors: past the shadows, drawn every frame, kept, drawn again this frame
static constexpr FColor RegionRamp[] = {FColor::FromHex(0x737373), FColor::FromHex(0x2F78DE), FColor::FromHex(0x4CB848), FColor::FromHex(0xDE3A2E)};
static constexpr FStringView RegionLabels[] = {"None", "Every frame", "Kept", "Redrawn"};

// The moved view's colors: what moved this step, and the gray of what stayed still, which really follows each surface's brightness
static constexpr FColor MovedRamp[] = {FColor::FromHex(0xF2332A), FColor::FromHex(0x737373)};
static constexpr FStringView MovedLabels[] = {"Moved", "Still"};

// The color the shaders give pixels that a ramp has no color for: no texture, or past the shadows
static constexpr FColor NoValueColor = FColor::FromHex(0x737373);

// The layer counts the Complexity legend shows; the last stands for it and everything past it
static constexpr int32 ComplexityLegendLayers[] = {1, 2, 4, 8, 16, 32, 64};

// The color of the frozen culling frustum's lines
static constexpr FColor FrozenColor = FColor::FromHex(0x4FD1E6);

// How far the frozen frustum's lines reach, in centimeters: a view with perspective sees without end, and one without sees both ways around its eye
static constexpr float FrozenDepth = 10000.0f;

// The menu group of the modes
static constexpr FStringView ModeGroup = "View Mode";

const FRenderViews::FModeView FRenderViews::Modes[] = {
    {.Name = MDebugDraw::DefaultMode, .Label = "Lit", .ViewMode = ESceneViewMode::Lit},
    {.Name = "unlit", .Label = "Unlit", .ViewMode = ESceneViewMode::Unlit},
    {.Name = WireframeMode, .Label = "Wireframe", .ViewMode = ESceneViewMode::Wireframe},
    {.Name = "lighting", .Label = "Lighting", .ViewMode = ESceneViewMode::Lighting},
    {.Name = "complexity", .Label = "Complexity", .ViewMode = ESceneViewMode::Complexity},
    {.Name = "exposure", .Label = "Exposure False Color", .ViewMode = ESceneViewMode::ExposureFalseColor},
    {.Name = "draws", .Label = "Draws", .ViewMode = ESceneViewMode::Draws},
    {.Name = "instances", .Label = "Instances", .ViewMode = ESceneViewMode::Instances},
    {.Name = "mips", .Label = "Mip Levels", .ViewMode = ESceneViewMode::MipLevels},
    {.Name = "cascades", .Label = "Shadow Cascades", .ViewMode = ESceneViewMode::ShadowCascades},
    {.Name = "shadow.regions", .Label = "Shadow Regions Redrawn", .ViewMode = ESceneViewMode::ShadowRegions},
    {.Name = "moved", .Label = "Moved", .ViewMode = ESceneViewMode::Moved},
};

const FRenderViews::FRampView FRenderViews::Ramps[] = {
    {.ViewMode = ESceneViewMode::Complexity, .Colors = ComplexityRamp, .Labels = {}, .bNoValue = false},
    {.ViewMode = ESceneViewMode::MipLevels, .Colors = MipRamp, .Labels = MipLabels, .bNoValue = true},
    {.ViewMode = ESceneViewMode::ShadowCascades, .Colors = CascadeRamp, .Labels = CascadeLabels, .bNoValue = true},
    {.ViewMode = ESceneViewMode::ShadowRegions, .Colors = RegionRamp, .Labels = RegionLabels, .bNoValue = false},
    {.ViewMode = ESceneViewMode::Moved, .Colors = MovedRamp, .Labels = MovedLabels, .bNoValue = false},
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
        for (const FRampView& Ramp : Ramps)
        {
            if (Ramp.ViewMode != Mode.ViewMode || Ramp.Labels.IsEmpty())
            {
                continue;
            }
            for (int32 Index = 0; Index < Ramp.Labels.Num(); ++Index)
            {
                Category.Legend.Add({.Color = Ramp.Colors[Index], .Label = FString(Ramp.Labels[Index])});
            }
            if (Ramp.bNoValue)
            {
                Category.Legend.Add({.Color = NoValueColor, .Label = "None"});
            }
        }
        Debug.AddCategory(Category);
    }
    Debug.AddCategory({.Name = FString(ProbeCategory), .Label = "Brightness Probe", .Group = "Light", .Color = FColor::FromHex(0xE6D04A)});
    Debug.AddCategory({.Name = FString(FreezeCategory), .Label = "Frozen Culling", .Group = "Rendering", .Color = FrozenColor});
}

void FRenderViews::FreezeCulling(bool bFrozen, const MWorld& World, FVector2 ViewportSize, FSceneView& View, TOptional<FFrozenCulling>& Frozen)
{
    if (!bFrozen)
    {
        Frozen.Reset();
        return;
    }
    if (!Frozen.IsSet())
    {
        // The frustum's corners: with perspective from the near plane out, without from behind the eye to as far in front
        const float Aspect = FMath::Max(ViewportSize.X, 1.0f) / FMath::Max(ViewportSize.Y, 1.0f);
        const bool bPerspective = View.Projection == ECameraProjection::Perspective;
        const float Depths[2] = {bPerspective ? FMath::Max(View.NearClip, 0.01f) : -FrozenDepth, FrozenDepth};
        const float Shorter = FMath::Max(View.ViewSize, 1.0f) * 0.5f;
        const FVector2 Flat = Aspect >= 1.0f ? FVector2{Shorter * Aspect, Shorter} : FVector2{Shorter, Shorter / Aspect};
        const FVector Forward = View.Rotation.RotateVector(FVector::Forward());
        const FVector Right = View.Rotation.RotateVector(FVector::Right());
        const FVector Up = View.Rotation.RotateVector(FVector::Up());
        const float Signs[4][2] = {{-1.0f, 1.0f}, {1.0f, 1.0f}, {1.0f, -1.0f}, {-1.0f, -1.0f}};
        FFrozenCulling& Kept = Frozen.Emplace();
        Kept.ViewProjection = MRenderer::GetViewProjection(View, ViewportSize);
        Kept.Eye = World.ToUniverse(View.Eye);
        for (int32 Side = 0; Side < 2; ++Side)
        {
            const float Height = bPerspective ? Depths[Side] * std::tan(FMath::DegreesToRadians(View.FieldOfView) * 0.5f) : Flat.Y;
            const float Width = bPerspective ? Height * Aspect : Flat.X;
            for (int32 Corner = 0; Corner < 4; ++Corner)
            {
                Kept.Corners[Side * 4 + Corner] = Forward * Depths[Side] + Right * (Width * Signs[Corner][0]) + Up * (Height * Signs[Corner][1]);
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

void FRenderViews::ApplyViews(FStringView Mode, FSceneView& View)
{
    View.ViewMode = FindMode(Mode);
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
    for (const FRampView& Ramp : Ramps)
    {
        if (Ramp.ViewMode == Mode)
        {
            return Ramp.Colors;
        }
    }
    return {};
}

FColor FRenderViews::GetHashColor(uint32 Value)
{
    // The mesh shader's hash, so a sprite's draw and a mesh's draw look alike; zero would hash to the darkest gray, so values count from one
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
