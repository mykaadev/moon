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

void FRenderViews::AddCategories(MDebugDraw& Debug)
{
    Debug.AddCategory({.Name = FString(ExposureCategory), .Label = "Exposure False Color", .Group = "Light", .Color = FColor::FromHex(0x4CB848)});
    Debug.AddCategory({.Name = FString(ProbeCategory), .Label = "Brightness Probe", .Group = "Light", .Color = FColor::FromHex(0xE6D04A)});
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
