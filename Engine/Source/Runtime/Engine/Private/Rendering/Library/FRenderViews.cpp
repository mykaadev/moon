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

// The menu group of the modes
static constexpr FStringView ModeGroup = "View Mode";

const FRenderViews::FModeView FRenderViews::Modes[] = {
    {.Name = MDebugDraw::DefaultMode, .Label = "Lit", .ViewMode = ESceneViewMode::Lit},
    {.Name = "unlit", .Label = "Unlit", .ViewMode = ESceneViewMode::Unlit},
    {.Name = WireframeMode, .Label = "Wireframe", .ViewMode = ESceneViewMode::Wireframe},
    {.Name = "lighting", .Label = "Lighting", .ViewMode = ESceneViewMode::Lighting},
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
        Debug.AddCategory(Category);
    }
    Debug.AddCategory({.Name = FString(ProbeCategory), .Label = "Brightness Probe", .Group = "Light", .Color = FColor::FromHex(0xE6D04A)});
}

void FRenderViews::ApplyViews(FStringView Mode, FSceneView& View)
{
    View.ViewMode = ESceneViewMode::Lit;
    for (const FModeView& Known : Modes)
    {
        if (Known.Name.Equals(Mode, ECaseSensitivity::Insensitive))
        {
            View.ViewMode = Known.ViewMode;
        }
    }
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
