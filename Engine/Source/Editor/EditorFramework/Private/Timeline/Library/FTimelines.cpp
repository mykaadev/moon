#include "Timeline/Library/FTimelines.h"

#include "UI/Library/FUIStyles.h"
#include "UI/Widgets/SUI.h"

// How much larger than what fits a timeline gets
static constexpr float MostZoom = 40.0f;

float FTimelines::GetScale(const FTimelineView& View, const FTimelineState& State, float Width)
{
    return Width * State.Zoom / FMath::Max(View.Length, 0.001f);
}

float FTimelines::Snap(float Time, float Step)
{
    return FMath::Max(Step > 0.0f ? FMath::Round(Time / Step) * Step : Time, 0.0f);
}

FTimelineChange FTimelines::Drag(const FTimelineView& View, const FTimelineChange& From, ETimelinePart Part, float By, int32 Tracks, bool bFree)
{
    const float Step = bFree ? 0.0f : View.Step;
    const float Least = View.Step > 0.0f ? View.Step : 0.01f;
    const float End = From.Start + From.Length;
    FTimelineChange To = From;
    if (Part == ETimelinePart::Body)
    {
        To.Start = FMath::Clamp(Snap(From.Start + By, Step), 0.0f, FMath::Max(View.Length - From.Length, 0.0f));
        To.Track = FMath::Clamp(From.Track + Tracks, 0, FMath::Max(View.Tracks.Num() - 1, 0));
    }
    else if (Part == ETimelinePart::StartEdge)
    {
        To.Start = FMath::Clamp(Snap(From.Start + By, Step), 0.0f, FMath::Max(End - Least, 0.0f));
        To.Length = End - To.Start;
    }
    else if (Part == ETimelinePart::EndEdge)
    {
        To.Length = FMath::Max(FMath::Min(Snap(End + By, Step), View.Length) - From.Start, Least);
    }
    return To;
}

void FTimelines::Zoom(const FTimelineView& View, FTimelineState& State, float Width, float At, float Factor)
{
    const float Time = State.Left + At / GetScale(View, State, Width);
    State.Zoom = FMath::Clamp(State.Zoom * Factor, 1.0f, MostZoom);
    State.Left = Time - At / GetScale(View, State, Width);
    Scroll(View, State, 0.0f);
}

void FTimelines::Scroll(const FTimelineView& View, FTimelineState& State, float Seconds)
{
    State.Left = FMath::Clamp(State.Left + Seconds, 0.0f, View.Length - View.Length / State.Zoom);
}

float FTimelines::GetRulerStep(float Step, float Scale, float Room)
{
    // One step, or 2, 5, 10, 20, 50 and so on of them
    static constexpr float Factors[] = {1.0f, 2.0f, 5.0f};
    const float Unit = Step > 0.0f ? Step : 0.01f;
    for (float Tens = 1.0f; Tens < 1000000.0f; Tens *= 10.0f)
    {
        for (const float Factor : Factors)
        {
            if (Unit * Factor * Tens * Scale >= Room)
            {
                return Unit * Factor * Tens;
            }
        }
    }
    return Unit * 1000000.0f;
}

FColor FTimelines::GetTypeColor(int32 Index)
{
    static constexpr EUIHue Hues[] = {EUIHue::Amber, EUIHue::Violet, EUIHue::Mint, EUIHue::Pink, EUIHue::Cyan, EUIHue::Orange, EUIHue::Green, EUIHue::Blue};
    return FUIStyles::GetHueColor(SUI::GetStyle(), Hues[static_cast<uint32>(FMath::Max(Index, 0)) % 8U]);
}
