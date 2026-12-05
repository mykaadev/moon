#include "Rendering/Library/FRenderViews.h"

#include "Debug/MDebugDraw.h"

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

// The layer counts the Complexity legend shows; the last stands for it and everything past it
static constexpr int32 ComplexityLegendLayers[] = {1, 2, 4, 8, 16, 32, 64};

// The menu group of the modes
static constexpr FStringView ModeGroup = "View Mode";

const FRenderViews::FModeView FRenderViews::Modes[] = {
    {.Name = MDebugDraw::DefaultMode, .Label = "Lit", .ViewMode = ESceneViewMode::Lit},
    {.Name = "unlit", .Label = "Unlit", .ViewMode = ESceneViewMode::Unlit},
    {.Name = WireframeMode, .Label = "Wireframe", .ViewMode = ESceneViewMode::Wireframe},
    {.Name = "lighting", .Label = "Lighting", .ViewMode = ESceneViewMode::Lighting},
    {.Name = "complexity", .Label = "Complexity", .ViewMode = ESceneViewMode::Complexity},
    {.Name = "exposure", .Label = "Exposure False Color", .ViewMode = ESceneViewMode::ExposureFalseColor},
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
        Debug.AddCategory(Category);
    }
    Debug.AddCategory({.Name = FString(ProbeCategory), .Label = "Brightness Probe", .Group = "Light", .Color = FColor::FromHex(0xE6D04A)});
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
    if (Mode == ESceneViewMode::Complexity)
    {
        return ComplexityRamp;
    }
    return {};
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
