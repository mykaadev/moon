#include "Insights/Library/FInsightsStats.h"

#if !ENGINE_BUILD_SHIPPING

    #include "Insights/Library/FInsights.h"
    #include "UI/Library/FUIStyles.h"

TArray<FTraceTimer> FInsightsStats::GetTimers(const FInsightsData& Data)
{
    const TArrayView<const FTraceFrame> Frames = FInsights::GetFrames(Data);
    const int32 Selected = FInsights::GetSelectedPlace(Data);
    if (Selected == IndexNone)
    {
        return {};
    }
    if (!Data.bTimersOverFrames)
    {
        return FTrace::ComputeTimers(Frames[Selected]);
    }

    // Each frame's timers, added up by name
    const int32 First = FMath::Clamp(Selected - TimerFrames / 2, 0, FMath::Max(Frames.Num() - TimerFrames, 0));
    const int32 Last = FMath::Min(First + TimerFrames, Frames.Num());
    TArray<FTraceTimer> Timers;
    for (int32 Place = First; Place < Last; ++Place)
    {
        for (const FTraceTimer& Timer : FTrace::ComputeTimers(Frames[Place]))
        {
            FTraceTimer* Sum = Timers.FindByPredicate([&Timer](const FTraceTimer& Candidate)
            {
                return Candidate.Name == Timer.Name;
            });
            if (Sum == nullptr)
            {
                FTraceTimer NewTimer;
                NewTimer.Name = Timer.Name;
                Timers.Add(NewTimer);
                Sum = &Timers.Last();
            }
            Sum->Count += Timer.Count;
            Sum->InclusiveMilliseconds += Timer.InclusiveMilliseconds;
            Sum->ExclusiveMilliseconds += Timer.ExclusiveMilliseconds;
            Sum->MaxMilliseconds = FMath::Max(Sum->MaxMilliseconds, Timer.MaxMilliseconds);
        }
    }
    Timers.Sort([](const FTraceTimer& Left, const FTraceTimer& Right)
    {
        return Left.InclusiveMilliseconds > Right.InclusiveMilliseconds;
    });
    return Timers;
}

TArray<FInsightsCounter> FInsightsStats::GetCounters(const FInsightsData& Data)
{
    const TArrayView<const FTraceFrame> Frames = FInsights::GetFrames(Data);
    TArray<FInsightsCounter> Counters;
    for (int32 Place = 0; Place < Frames.Num(); ++Place)
    {
        for (const FTraceCounter& Counter : Frames[Place].Counters)
        {
            const FStringView Name(Counter.Name);
            FInsightsCounter* Found = Counters.FindByPredicate([Name](const FInsightsCounter& Candidate)
            {
                return Candidate.Name == Name;
            });
            if (Found == nullptr)
            {
                FInsightsCounter NewCounter;
                NewCounter.Name = FString(Name);
                NewCounter.Values.SetNum(Frames.Num());
                Counters.Add(MoveTemp(NewCounter));
                Found = &Counters.Last();
            }
            Found->Values[Place] = Counter.Value;
            Found->Max = FMath::Max(Found->Max, Counter.Value);
        }
    }
    return Counters;
}

TArray<FInsightsLogLine> FInsightsStats::GetLogLines(const FInsightsData& Data)
{
    TArray<FInsightsLogLine> Lines;
    for (const FTraceFrame& Frame : FInsights::GetFrames(Data))
    {
        for (const FTraceMessage& Message : Frame.Messages)
        {
            Lines.Add(FInsightsLogLine(Frame.Index, &Message));
        }
    }
    return Lines;
}

FInsightsDetails FInsightsStats::GetDetails(const FInsightsData& Data)
{
    FInsightsDetails Details;
    const int32 Place = FInsights::GetSelectedPlace(Data);
    if (Place == IndexNone)
    {
        Details.Title = "No frames yet";
        return Details;
    }
    const TArrayView<const FTraceFrame> Frames = FInsights::GetFrames(Data);
    const FTraceFrame& Frame = Frames[Place];
    if (Frame.Zones.IsValidIndex(Data.SelectedZone))
    {
        AddZoneDetails(Details, Frame, Data.SelectedZone);
    }
    else
    {
        AddFrameDetails(Details, Frame);
    }
    return Details;
}

TArray<FInsightsLane> FInsightsStats::GetLanes(const FTraceFrame& Frame)
{
    TArray<FInsightsLane> Lanes;
    Lanes.Add(FInsightsLane());
    for (const FTraceZone& Zone : Frame.Zones)
    {
        FInsightsLane* Lane = Lanes.FindByPredicate([&Zone](const FInsightsLane& Candidate)
        {
            return Candidate.Thread == Zone.Thread;
        });
        if (Lane == nullptr)
        {
            Lanes.Add(FInsightsLane(Zone.Thread));
            Lane = &Lanes.Last();
        }
        Lane->Rows = FMath::Max(Lane->Rows, Zone.Depth + 1);
    }
    Lanes.Sort([](const FInsightsLane& First, const FInsightsLane& Second)
    {
        return First.Thread < Second.Thread;
    });
    return Lanes;
}

FString FInsightsStats::GetThreadName(int32 Thread)
{
    if (Thread == FTrace::GpuThread)
    {
        return "GPU";
    }
    return Thread == 0 ? FString("Main thread") : FString::Format("Thread {}", Thread);
}

FStringView FInsightsStats::GetThreadRole(int32 Thread)
{
    if (Thread == FTrace::GpuThread)
    {
        return "graphics queue";
    }
    return Thread == 0 ? "game + render" : "worker";
}

EFrameSpeed FInsightsStats::GetFrameSpeed(double Milliseconds)
{
    if (Milliseconds > Budget60Milliseconds)
    {
        return EFrameSpeed::Hitch;
    }
    return Milliseconds > Budget120Milliseconds ? EFrameSpeed::OverBudget : EFrameSpeed::Fast;
}

FString FInsightsStats::FormatMilliseconds(double Milliseconds)
{
    if (Milliseconds < 1.0)
    {
        return FString::Format("{:.0f} \xC2\xB5s", Milliseconds * 1000.0);
    }
    return FString::Format("{:.2f} ms", Milliseconds);
}

FColor FInsightsStats::GetZoneColor(const FUIStyle& Style, FStringView Name)
{
    static constexpr EUIHue Hues[] = {EUIHue::Blue, EUIHue::Mint, EUIHue::Amber, EUIHue::Violet, EUIHue::Steel, EUIHue::Pink,
        EUIHue::Cyan, EUIHue::Violet};
    uint64 Hash = 1469598103934665603ull;
    for (const char Character : Name)
    {
        Hash = (Hash ^ static_cast<uint8>(Character)) * 1099511628211ull;
    }
    // Zones stay dark enough for light text on top
    const EUIHue Hue = Hues[Hash % static_cast<uint64>(GetArrayCount(Hues))];
    return FColor::Lerp(Style.Colors.Base, FUIStyles::GetHueColor(Style, Hue), 0.45f);
}

void FInsightsStats::AddFrameDetails(FInsightsDetails& Details, const FTraceFrame& Frame)
{
    const double Milliseconds = Frame.GetMilliseconds();
    Details.Title = FString::Format("Frame {}", Frame.Index);
    const double Busy = AddBudget(Details, Frame);

    const EFrameSpeed Speed = GetFrameSpeed(Milliseconds);
    const FString Status = Speed == EFrameSpeed::Hitch ? FString("Hitch: over the 60 fps budget") : (Speed == EFrameSpeed::OverBudget ? FString("Over the 120 fps budget") : FString("Within budget"));
    Details.Facts.Add(FInsightsFact("Frame time", FormatMilliseconds(Milliseconds)));
    Details.Facts.Add(FInsightsFact("Frame rate", FString::Format("{:.0f} fps", 1000.0 / FMath::Max(Milliseconds, 0.001))));
    Details.Facts.Add(FInsightsFact("Main thread busy", FormatMilliseconds(Busy)));
    for (const FTraceCounter& Counter : Frame.Counters)
    {
        if (FStringView(Counter.Name) == "Application.FixedSteps")
        {
            Details.Facts.Add(FInsightsFact("Fixed steps", FString::Format("{:g}", Counter.Value)));
        }
    }
    Details.Facts.Add(FInsightsFact("Zones", FString::Format("{}", Frame.Zones.Num())));
    Details.Facts.Add(FInsightsFact("Log lines", FString::Format("{}", Frame.Messages.Num())));
    Details.Facts.Add(FInsightsFact("Status", Status, Speed == EFrameSpeed::Hitch));
    if (Speed == EFrameSpeed::Hitch)
    {
        Details.Hint = "This frame is a hitch. Click the widest bar in the Main thread track to see why.";
    }
}

double FInsightsStats::AddBudget(FInsightsDetails& Details, const FTraceFrame& Frame)
{
    // The main thread's top-level zones, added up by name, in the order they ran
    double Busy = 0.0;
    for (const FTraceZone& Zone : Frame.Zones)
    {
        if (Zone.Thread != 0 || Zone.Depth != 0)
        {
            continue;
        }
        const double ZoneMilliseconds = Zone.GetMilliseconds();
        Busy += ZoneMilliseconds;
        const FStringView Name(Zone.Name);
        if (FInsightsBudgetPart* const Part = Details.Budget.FindByPredicate([Name](const FInsightsBudgetPart& Candidate)
        {
            return Candidate.Name == Name;
        }))
        {
            Part->Milliseconds += ZoneMilliseconds;
        }
        else
        {
            Details.Budget.Add(FInsightsBudgetPart(Name, ZoneMilliseconds));
        }
    }
    Details.Budget.Sort([&Frame](const FInsightsBudgetPart& First, const FInsightsBudgetPart& Second)
    {
        const auto StartOf = [&Frame](FStringView Name)
        {
            const FTraceZone* const Zone = Frame.Zones.FindByPredicate([Name](const FTraceZone& Candidate)
            {
                return Candidate.Thread == 0 && Candidate.Depth == 0 && FStringView(Candidate.Name) == Name;
            });
            return Zone != nullptr ? Zone->StartNanoseconds : 0ull;
        };
        return StartOf(First.Name) < StartOf(Second.Name);
    });
    return Busy;
}

void FInsightsStats::AddZoneDetails(FInsightsDetails& Details, const FTraceFrame& Frame, int32 Zone)
{
    const FTraceZone& Selected = Frame.Zones[Zone];
    const FStringView Name(Selected.Name);
    const double Milliseconds = Selected.GetMilliseconds();
    Details.Title = "Timing event";

    // The zones it lies in, outermost first, and the zones directly in it
    TArray<const FTraceZone*> Parents;
    for (int32 Index = 0; Index < Frame.Zones.Num(); ++Index)
    {
        const FTraceZone& Other = Frame.Zones[Index];
        if (Contains(Other, Selected))
        {
            Parents.Add(&Other);
        }
        if (Contains(Selected, Other) && Other.Depth == Selected.Depth + 1)
        {
            Details.Children.Add(Index);
        }
    }
    Parents.Sort([](const FTraceZone* First, const FTraceZone* Second)
    {
        return First->Depth < Second->Depth;
    });
    FString Path;
    for (const FTraceZone* const Parent : Parents)
    {
        Path += FString::Format("{} \xE2\x80\xBA ", Parent->Name);
    }
    Path += Name;

    const double StartMilliseconds = static_cast<double>(Selected.StartNanoseconds - Frame.StartNanoseconds) / 1.0e6;
    const double FrameShare = Milliseconds / FMath::Max(Frame.GetMilliseconds(), 0.001) * 100.0;
    Details.Facts.Add(FInsightsFact("Name", FString(Name)));
    Details.Facts.Add(FInsightsFact("Thread", GetThreadName(Selected.Thread)));
    Details.Facts.Add(FInsightsFact("Start", FString::Format("{} into the frame", FormatMilliseconds(StartMilliseconds))));
    Details.Facts.Add(FInsightsFact("Duration", FormatMilliseconds(Milliseconds), Milliseconds > LongZoneMilliseconds));
    Details.Facts.Add(FInsightsFact("Of frame", FString::Format("{:.1f} %", FrameShare)));
    Details.Facts.Add(FInsightsFact("Path", Path));

    int32 SameName = 0;
    for (const FTraceZone& Other : Frame.Zones)
    {
        SameName += FStringView(Other.Name) == Name ? 1 : 0;
    }
    if (Name == "Present")
    {
        Details.Hint = "Present waits for the display when vsync is on. A long Present means the frame finished early, not that it was slow.";
    }
    else if (Name.Contains("FixedUpdate") && SameName > 1)
    {
        Details.Hint = FString::Format("{} fixed steps ran in this frame to catch up with real time, usually after a slow frame.", SameName);
    }
    else if (Milliseconds > LongZoneMilliseconds && !Details.Children.IsEmpty())
    {
        Details.Hint = "Look at the children to see which part takes the time.";
    }
}

bool FInsightsStats::Contains(const FTraceZone& Outer, const FTraceZone& Inner)
{
    return &Outer != &Inner && Outer.Thread == Inner.Thread && Outer.Depth < Inner.Depth && Outer.StartNanoseconds <= Inner.StartNanoseconds && Outer.EndNanoseconds >= Inner.EndNanoseconds;
}

#endif
