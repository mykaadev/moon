#include "Insights/Library/FInsights.h"

#if !ENGINE_BUILD_SHIPPING

    #include "Application/MApplication.h"
    #include "FileSystem/Library/FFileSystem.h"
    #include "FileSystem/Library/FPath.h"
    #include "Insights/Library/FInsightsLink.h"
    #include "Platform/Library/FPlatformPaths.h"

TResult<void> FInsights::Start(FInsightsData& Data, MApplication& Application)
{
    FInsightsLink::Start(Data, Application);
    Data.bStarted = true;
    if (const TOptional<FString> Trace = Application.GetCommandLine().GetValue("Trace"))
    {
        return OpenTrace(Data, Trace.GetValue());
    }
    return {};
}

void FInsights::Stop(FInsightsData& Data, MApplication& Application)
{
    FInsightsLink::Stop(Data, Application);
    Data.bStarted = false;
}

TOptional<FString> FInsights::Update(FInsightsData& Data, MApplication& Application)
{
    RefreshShown(Data, Application);
    FInsightsLink::Update(Data, Application);
    Data.bPanelDrawn = false;
    if (const TOptional<FString> Chosen = Data.OpenDialog.TakeResult())
    {
        if (const TResult<void> Opened = OpenTrace(Data, Chosen.GetValue()); Opened.IsError())
        {
            return Opened.GetError().Message;
        }
    }
    return Data.OpenDialog.TakeError();
}

void FInsights::MarkPanelDrawn(FInsightsData& Data)
{
    Data.bPanelDrawn = true;
}

TArray<FInsightsSession> FInsights::GetSessions(const FInsightsData& Data, const MApplication& Application)
{
    TArray<FInsightsSession> Sessions;
    Sessions.Add({
        .Name = FString::Format("{} \xC2\xB7 this program", Application.GetTitle()),
        .Detail = Data.ShownPath.IsEmpty() && Data.bFollowing ? FString("recording") : FString("live"),
        .Path = FString(),
        .Kind = EInsightsSessionKind::ThisProgram,
        .bShown = Data.ShownPath.IsEmpty(),
    });
    Sessions.Append(FInsightsLink::GetSessions(Data, Application.GetRunSeconds()));
    const TResult<FString> Folder = GetTracesDirectory();
    const TResult<TArray<FString>> Files = Folder.IsOk() ? FFileSystem::ListFiles(Folder.GetValue()) : TResult<TArray<FString>>(Folder.GetError());
    if (Files.IsOk())
    {
        for (int32 Index = Files->Num() - 1; Index >= 0; --Index)
        {
            const FString& File = (*Files)[Index];
            if (File.EndsWith(FString::Format(".{}", MTraceRecording::FileExtension)))
            {
                Sessions.Add({.Name = FPath::GetBaseFileName(File), .Detail = "saved trace", .Path = File, .Kind = EInsightsSessionKind::Saved, .bShown = Data.ShownPath == File});
            }
        }
    }
    return Sessions;
}

TResult<void> FInsights::ShowSession(FInsightsData& Data, const FInsightsSession& Session)
{
    if (Session.Kind == EInsightsSessionKind::ThisProgram)
    {
        ShowLiveTrace(Data);
        return {};
    }
    return OpenTrace(Data, Session.Path);
}

TResult<void> FInsights::OpenTrace(FInsightsData& Data, FStringView Path)
{
    FString File(Path);
    if (!FFileSystem::IsFile(File))
    {
        if (const TResult<FString> Folder = GetTracesDirectory(); Folder.IsOk())
        {
            File = FPath::Combine(Folder.GetValue(), Path);
        }
    }
    TResult<MTraceRecording> Opened = MTraceRecording::Open(File);
    if (Opened.IsError())
    {
        return Opened.GetError();
    }
    const TResult<FString> LiveFolder = FInsightsLink::GetLiveDirectory();
    const bool bLive = LiveFolder.IsOk() && FPath::Normalize(FPath::GetDirectory(File)) == FPath::Normalize(LiveFolder.GetValue());
    Show(Data, Opened.StealValue(), File, bLive);
    Data.ShownStamp = FFileSystem::GetChangeStamp(File);
    return {};
}

void FInsights::ShowLiveTrace(FInsightsData& Data)
{
    Show(Data, MTraceRecording::Capture(), "", false);
}

void FInsights::OpenTraceDialog(FInsightsData& Data, MApplication& Application)
{
    const TResult<FString> Folder = GetTracesDirectory();
    Data.OpenDialog.OpenFile(Application.GetWindow(), "Traces", MTraceRecording::FileExtension, Folder.IsOk() ? FStringView(Folder.GetValue()) : FStringView());
}

void FInsights::ToggleFollowing(FInsightsData& Data)
{
    if (!CanFollow(Data))
    {
        ShowLiveTrace(Data);
        return;
    }
    Data.bFollowing = !Data.bFollowing;
    if (Data.bFollowing)
    {
        Data.SelectedFrameIndex = 0;
        Data.SelectedZone = IndexNone;
        Data.NextRefreshSeconds = 0.0;
        Data.ShownStamp.Reset();
    }
}

FString FInsights::GetShownName(const FInsightsData& Data, const MApplication& Application)
{
    if (Data.ShownPath.IsEmpty())
    {
        return Application.GetTitle();
    }
    return FPath::GetFileName(Data.ShownPath);
}

bool FInsights::CanFollow(const FInsightsData& Data)
{
    return Data.ShownPath.IsEmpty() || Data.bShownLive;
}

TArray<FInsightsChannel> FInsights::GetChannels()
{
    return {
        {.Name = "Frames", .Cost = "always", .Channel = {}, .bOn = true},
        {.Name = "CPU", .Cost = "low", .Channel = ETraceChannel::Cpu, .bOn = FTrace::IsChannelOn(ETraceChannel::Cpu)},
        {.Name = "Counters", .Cost = "low", .Channel = ETraceChannel::Counters, .bOn = FTrace::IsChannelOn(ETraceChannel::Counters)},
        {.Name = "Log", .Cost = "low", .Channel = ETraceChannel::Log, .bOn = FTrace::IsChannelOn(ETraceChannel::Log)},
        {.Name = "GPU", .Cost = "low", .Channel = ETraceChannel::Gpu, .bOn = FTrace::IsChannelOn(ETraceChannel::Gpu)},
    };
}

TResult<FString> FInsights::GetTracesDirectory()
{
    const TResult<FString> UserData = FPlatformPaths::GetUserDataDirectory("Engine");
    if (UserData.IsError())
    {
        return UserData.GetError();
    }
    return FPath::Combine(UserData.GetValue(), "Traces");
}

TResult<FString> FInsights::SaveTrace(const FInsightsData& Data)
{
    const TArrayView<const FTraceFrame> Frames = GetFrames(Data);
    if (Frames.IsEmpty())
    {
        return MakeError("There are no frames to save yet.");
    }
    const TResult<FString> Folder = GetTracesDirectory();
    if (Folder.IsError())
    {
        return Folder.GetError();
    }
    if (const TResult<void> Created = FFileSystem::CreateDirectories(Folder.GetValue()); Created.IsError())
    {
        return Created.GetError();
    }

    // Named by the frames it holds, such as Frames-1200-1799.mtrace
    const FString Base = FString::Format("Frames-{}-{}", Frames[0].Index, Frames[Frames.Num() - 1].Index);
    FString Path = FPath::Combine(Folder.GetValue(), FString::Format("{}.{}", Base, MTraceRecording::FileExtension));
    for (int32 Copy = 2; FFileSystem::Exists(Path); ++Copy)
    {
        Path = FPath::Combine(Folder.GetValue(), FString::Format("{} {}.{}", Base, Copy, MTraceRecording::FileExtension));
    }
    if (const TResult<void> Saved = Data.Shown->Save(Path); Saved.IsError())
    {
        return Saved.GetError();
    }
    return Path;
}

TResult<FString> FInsights::ExportTrace(const FInsightsData& Data)
{
    const TArrayView<const FTraceFrame> Frames = GetFrames(Data);
    if (Frames.IsEmpty())
    {
        return MakeError("There are no frames to export yet.");
    }
    const TResult<FString> Folder = GetTracesDirectory();
    if (Folder.IsError())
    {
        return Folder.GetError();
    }
    if (const TResult<void> Created = FFileSystem::CreateDirectories(Folder.GetValue()); Created.IsError())
    {
        return Created.GetError();
    }
    const FString Base = Data.ShownPath.IsEmpty() || Data.bShownLive ? FString::Format("Frames-{}-{}", Frames[0].Index, Frames[Frames.Num() - 1].Index) : FPath::GetBaseFileName(Data.ShownPath);
    const FString Path = FPath::Combine(Folder.GetValue(), FString::Format("{}.json", Base));
    if (const TResult<void> Exported = Data.Shown->ExportChromeTrace(Path); Exported.IsError())
    {
        return Exported.GetError();
    }
    return Path;
}

TArrayView<const FTraceFrame> FInsights::GetFrames(const FInsightsData& Data)
{
    return Data.Shown.IsValid() ? Data.Shown->GetFrames() : TArrayView<const FTraceFrame>();
}

const FTraceFrame* FInsights::GetSelectedFrame(const FInsightsData& Data)
{
    const int32 Place = GetSelectedPlace(Data);
    return Place != IndexNone ? &GetFrames(Data)[Place] : nullptr;
}

void FInsights::SelectFrame(FInsightsData& Data, uint64 Index)
{
    if (Index != Data.SelectedFrameIndex)
    {
        Data.SelectedZone = IndexNone;
        Data.Zoom = 1.0;
    }
    Data.SelectedFrameIndex = Index;
    Data.bFollowing = false;
}

void FInsights::SelectNextHitch(FInsightsData& Data)
{
    const TArrayView<const FTraceFrame> Frames = GetFrames(Data);
    const int32 Selected = GetSelectedPlace(Data);
    for (int32 Step = 1; Step <= Frames.Num(); ++Step)
    {
        const FTraceFrame& Frame = Frames[(Selected + Step) % Frames.Num()];
        if (Frame.GetMilliseconds() > Budget60Milliseconds)
        {
            SelectFrame(Data, Frame.Index);
            return;
        }
    }
}

void FInsights::SelectZone(FInsightsData& Data, int32 Zone)
{
    if (const FTraceFrame* const Frame = GetSelectedFrame(Data))
    {
        Data.SelectedFrameIndex = Frame->Index;
        Data.SelectedZone = Frame->Zones.IsValidIndex(Zone) ? Zone : IndexNone;
        Data.bFollowing = false;
    }
}

void FInsights::HighlightTimer(FInsightsData& Data, FStringView Name)
{
    Data.HighlightedTimer = Name == Data.HighlightedTimer ? FString() : FString(Name);
}

void FInsights::SetTimersOverFrames(FInsightsData& Data, bool bOverFrames)
{
    Data.bTimersOverFrames = bOverFrames;
}

void FInsights::Zoom(FInsightsData& Data, double Factor, TOptional<double> Around)
{
    const FTraceFrame* const Frame = GetSelectedFrame(Data);
    if (Frame == nullptr)
    {
        return;
    }
    // The point Around stays at the same place across the window
    const FInsightsWindow Window = GetWindow(Data, *Frame);
    const double Point = Around.IsSet() ? Around.GetValue() : GetFocus(Data, *Frame);
    const double NewZoom = FMath::Clamp(Data.Zoom * Factor, 1.0, MaxZoom);
    const double Width = Window.End - Window.Start;
    const double NewWidth = GetSpanMilliseconds(*Frame) / NewZoom;
    const double Fraction = Around.IsSet() && Width > 0.0 ? (Point - Window.Start) / Width : 0.5;
    Data.Zoom = NewZoom;
    Data.WindowCenter = Point - Fraction * NewWidth + NewWidth * 0.5;
}

void FInsights::FitFrame(FInsightsData& Data)
{
    Data.Zoom = 1.0;
}

void FInsights::Pan(FInsightsData& Data, int32 Direction)
{
    if (const FTraceFrame* const Frame = GetSelectedFrame(Data))
    {
        const FInsightsWindow Window = GetWindow(Data, *Frame);
        Data.WindowCenter = (Window.Start + Window.End) * 0.5 + static_cast<double>(Direction) * (Window.End - Window.Start) / 3.0;

        // Kept inside the frame, so panning back starts moving at once
        const FInsightsWindow Moved = GetWindow(Data, *Frame);
        Data.WindowCenter = (Moved.Start + Moved.End) * 0.5;
    }
}

double FInsights::GetSpanMilliseconds(const FTraceFrame& Frame)
{
    uint64 End = Frame.EndNanoseconds;
    for (const FTraceZone& Zone : Frame.Zones)
    {
        End = FMath::Max(End, Zone.EndNanoseconds);
    }
    return static_cast<double>(End - Frame.StartNanoseconds) / 1.0e6;
}

FInsightsWindow FInsights::GetWindow(const FInsightsData& Data, const FTraceFrame& Frame)
{
    const double Length = FMath::Max(GetSpanMilliseconds(Frame), 0.001);
    if (Data.Zoom <= 1.0)
    {
        return {.Start = 0.0, .End = Length};
    }
    const double Width = Length / Data.Zoom;
    const double Center = FMath::Clamp(Data.WindowCenter, Width * 0.5, Length - Width * 0.5);
    return {.Start = Center - Width * 0.5, .End = Center + Width * 0.5};
}

TArray<FTraceTimer> FInsights::GetTimers(const FInsightsData& Data)
{
    const TArrayView<const FTraceFrame> Frames = GetFrames(Data);
    const int32 Selected = GetSelectedPlace(Data);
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
                { return Candidate.Name == Timer.Name; });
            if (Sum == nullptr)
            {
                Timers.Add(FTraceTimer{.Name = Timer.Name});
                Sum = &Timers.Last();
            }
            Sum->Count += Timer.Count;
            Sum->InclusiveMilliseconds += Timer.InclusiveMilliseconds;
            Sum->ExclusiveMilliseconds += Timer.ExclusiveMilliseconds;
            Sum->MaxMilliseconds = FMath::Max(Sum->MaxMilliseconds, Timer.MaxMilliseconds);
        }
    }
    Timers.Sort([](const FTraceTimer& Left, const FTraceTimer& Right)
        { return Left.InclusiveMilliseconds > Right.InclusiveMilliseconds; });
    return Timers;
}

TArray<FInsightsCounter> FInsights::GetCounters(const FInsightsData& Data)
{
    const TArrayView<const FTraceFrame> Frames = GetFrames(Data);
    TArray<FInsightsCounter> Counters;
    for (int32 Place = 0; Place < Frames.Num(); ++Place)
    {
        for (const FTraceCounter& Counter : Frames[Place].Counters)
        {
            const FStringView Name(Counter.Name != nullptr ? Counter.Name : "");
            FInsightsCounter* Found = Counters.FindByPredicate([Name](const FInsightsCounter& Candidate)
                { return Candidate.Name == Name; });
            if (Found == nullptr)
            {
                Counters.Add({.Name = FString(Name), .Values = {}, .Max = 0.0});
                Found = &Counters.Last();
                Found->Values.SetNum(Frames.Num());
            }
            Found->Values[Place] = Counter.Value;
            Found->Max = FMath::Max(Found->Max, Counter.Value);
        }
    }
    return Counters;
}

TArray<FInsightsLogLine> FInsights::GetLogLines(const FInsightsData& Data)
{
    TArray<FInsightsLogLine> Lines;
    for (const FTraceFrame& Frame : GetFrames(Data))
    {
        for (const FTraceMessage& Message : Frame.Messages)
        {
            Lines.Add({.Frame = Frame.Index, .Message = &Message});
        }
    }
    return Lines;
}

FInsightsDetails FInsights::GetDetails(const FInsightsData& Data)
{
    FInsightsDetails Details;
    const int32 Place = GetSelectedPlace(Data);
    if (Place == IndexNone)
    {
        Details.Title = "No frames yet";
        return Details;
    }
    const TArrayView<const FTraceFrame> Frames = GetFrames(Data);
    const FTraceFrame& Frame = Frames[Place];
    if (Frame.Zones.IsValidIndex(Data.SelectedZone))
    {
        AddZoneDetails(Details, Frame, Data.SelectedZone);
    }
    else
    {
        AddFrameDetails(Details, Frames, Place);
    }
    return Details;
}

TArray<FInsightsLane> FInsights::GetLanes(const FTraceFrame& Frame)
{
    TArray<FInsightsLane> Lanes;
    Lanes.Add(FInsightsLane{.Thread = 0, .Rows = 1});
    for (const FTraceZone& Zone : Frame.Zones)
    {
        FInsightsLane* Lane = Lanes.FindByPredicate([&Zone](const FInsightsLane& Candidate) { return Candidate.Thread == Zone.Thread; });
        if (Lane == nullptr)
        {
            Lanes.Add(FInsightsLane{.Thread = Zone.Thread, .Rows = 1});
            Lane = &Lanes.Last();
        }
        Lane->Rows = FMath::Max(Lane->Rows, Zone.Depth + 1);
    }
    Lanes.Sort([](const FInsightsLane& First, const FInsightsLane& Second) { return First.Thread < Second.Thread; });
    return Lanes;
}

FString FInsights::GetThreadName(int32 Thread)
{
    if (Thread == FTrace::GpuThread)
    {
        return "GPU";
    }
    return Thread == 0 ? FString("Main thread") : FString::Format("Thread {}", Thread);
}

FStringView FInsights::GetThreadRole(int32 Thread)
{
    if (Thread == FTrace::GpuThread)
    {
        return "graphics queue";
    }
    return Thread == 0 ? "game + render" : "worker";
}

EFrameSpeed FInsights::GetFrameSpeed(double Milliseconds)
{
    if (Milliseconds > Budget60Milliseconds)
    {
        return EFrameSpeed::Hitch;
    }
    return Milliseconds > Budget120Milliseconds ? EFrameSpeed::OverBudget : EFrameSpeed::Fast;
}

FString FInsights::FormatMilliseconds(double Milliseconds)
{
    if (Milliseconds < 1.0)
    {
        return FString::Format("{:.0f} \xC2\xB5s", Milliseconds * 1000.0);
    }
    return FString::Format("{:.2f} ms", Milliseconds);
}

FColor FInsights::GetZoneColor(FStringView Name)
{
    static constexpr uint32 Palette[] = {0x35567F, 0x3E6F54, 0x76592A, 0x5E4785, 0x4E5868, 0x874550, 0x3F6286, 0x57507F};
    uint64 Hash = 1469598103934665603ull;
    for (const char Character : Name)
    {
        Hash = (Hash ^ static_cast<uint8>(Character)) * 1099511628211ull;
    }
    return FColor::FromHex(Palette[Hash % 8]);
}

void FInsights::Show(FInsightsData& Data, MTraceRecording Recording, FStringView Path, bool bLive)
{
    Data.Shown = MakeShared<MTraceRecording>(MoveTemp(Recording));
    Data.ShownPath = FString(Path);
    Data.bShownLive = bLive;
    Data.bFollowing = Path.IsEmpty() || bLive;
    Data.ShownStamp.Reset();
    Data.SelectedFrameIndex = 0;
    Data.SelectedZone = IndexNone;
    Data.Zoom = 1.0;
}

void FInsights::RefreshShown(FInsightsData& Data, MApplication& Application)
{
    const double Now = Application.GetRunSeconds();
    if (!Data.Shown.IsValid())
    {
        ShowLiveTrace(Data);
    }
    if (!Data.bFollowing || Now < Data.NextRefreshSeconds)
    {
        return;
    }
    Data.NextRefreshSeconds = Now + 0.25;
    if (Data.ShownPath.IsEmpty())
    {
        Data.Shown = MakeShared<MTraceRecording>(MTraceRecording::Capture());
    }
    else if (const TOptional<uint64> Stamp = FFileSystem::GetChangeStamp(Data.ShownPath); Stamp.IsSet() && Stamp != Data.ShownStamp)
    {
        if (TResult<MTraceRecording> Read = MTraceRecording::Open(Data.ShownPath); Read.IsOk())
        {
            Data.Shown = MakeShared<MTraceRecording>(Read.StealValue());
            Data.ShownStamp = Stamp;
        }
    }
    Data.SelectedFrameIndex = 0;
    Data.SelectedZone = IndexNone;
}

int32 FInsights::GetSelectedPlace(const FInsightsData& Data)
{
    const TArrayView<const FTraceFrame> Frames = GetFrames(Data);
    if (Frames.IsEmpty())
    {
        return IndexNone;
    }
    for (int32 Place = Frames.Num() - 1; Place >= 0; --Place)
    {
        if (Frames[Place].Index == Data.SelectedFrameIndex)
        {
            return Place;
        }
    }
    return Frames.Num() - 1;
}

double FInsights::GetFocus(const FInsightsData& Data, const FTraceFrame& Frame)
{
    if (Frame.Zones.IsValidIndex(Data.SelectedZone))
    {
        const FTraceZone& Zone = Frame.Zones[Data.SelectedZone];
        return static_cast<double>((Zone.StartNanoseconds + Zone.EndNanoseconds) / 2 - Frame.StartNanoseconds) / 1.0e6;
    }
    const FInsightsWindow Window = GetWindow(Data, Frame);
    return (Window.Start + Window.End) * 0.5;
}

void FInsights::AddFrameDetails(FInsightsDetails& Details, TArrayView<const FTraceFrame> Frames, int32 Place)
{
    const FTraceFrame& Frame = Frames[Place];
    const double Milliseconds = Frame.GetMilliseconds();
    Details.Title = FString::Format("Frame {}", Frame.Index);

    // The main thread's top-level zones, added up by name, in the order they ran
    double Busy = 0.0;
    for (const FTraceZone& Zone : Frame.Zones)
    {
        if (Zone.Thread != 0 || Zone.Depth != 0)
        {
            continue;
        }
        const double ZoneMilliseconds = static_cast<double>(Zone.EndNanoseconds - Zone.StartNanoseconds) / 1.0e6;
        Busy += ZoneMilliseconds;
        const FStringView Name(Zone.Name != nullptr ? Zone.Name : "");
        if (FInsightsBudgetPart* const Part = Details.Budget.FindByPredicate([Name](const FInsightsBudgetPart& Candidate) { return Candidate.Name == Name; }))
        {
            Part->Milliseconds += ZoneMilliseconds;
        }
        else
        {
            Details.Budget.Add({.Name = FString(Name), .Milliseconds = ZoneMilliseconds});
        }
    }
    Details.Budget.Sort([&Frame](const FInsightsBudgetPart& First, const FInsightsBudgetPart& Second)
    {
        const auto StartOf = [&Frame](FStringView Name)
        {
            const FTraceZone* const Zone = Frame.Zones.FindByPredicate([Name](const FTraceZone& Candidate) { return Candidate.Thread == 0 && Candidate.Depth == 0 && FStringView(Candidate.Name) == Name; });
            return Zone != nullptr ? Zone->StartNanoseconds : 0ull;
        };
        return StartOf(First.Name) < StartOf(Second.Name);
    });

    const EFrameSpeed Speed = GetFrameSpeed(Milliseconds);
    Details.Facts.Add({"Frame time", FormatMilliseconds(Milliseconds)});
    Details.Facts.Add({"Frame rate", FString::Format("{:.0f} fps", 1000.0 / FMath::Max(Milliseconds, 0.001))});
    Details.Facts.Add({"Main thread busy", FormatMilliseconds(Busy)});
    for (const FTraceCounter& Counter : Frame.Counters)
    {
        if (FStringView(Counter.Name) == "Application.FixedSteps")
        {
            Details.Facts.Add({"Fixed steps", FString::Format("{:g}", Counter.Value)});
        }
    }
    Details.Facts.Add({"Zones", FString::Format("{}", Frame.Zones.Num())});
    Details.Facts.Add({"Log lines", FString::Format("{}", Frame.Messages.Num())});
    Details.Facts.Add({
        .Label = "Status",
        .Value = Speed == EFrameSpeed::Hitch ? FString("Hitch: over the 60 fps budget") : (Speed == EFrameSpeed::OverBudget ? FString("Over the 120 fps budget") : FString("Within budget")),
        .bWarning = Speed == EFrameSpeed::Hitch,
    });
    if (Speed == EFrameSpeed::Hitch)
    {
        Details.Hint = "This frame is a hitch. Click the widest bar in the Main thread track to see why.";
    }
}

void FInsights::AddZoneDetails(FInsightsDetails& Details, const FTraceFrame& Frame, int32 Zone)
{
    const FTraceZone& Selected = Frame.Zones[Zone];
    const FStringView Name(Selected.Name != nullptr ? Selected.Name : "");
    const double Milliseconds = static_cast<double>(Selected.EndNanoseconds - Selected.StartNanoseconds) / 1.0e6;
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
    Parents.Sort([](const FTraceZone* First, const FTraceZone* Second) { return First->Depth < Second->Depth; });
    FString Path;
    for (const FTraceZone* const Parent : Parents)
    {
        Path += FString::Format("{} \xE2\x80\xBA ", Parent->Name);
    }
    Path += Name;

    Details.Facts.Add({"Name", FString(Name)});
    Details.Facts.Add({"Thread", GetThreadName(Selected.Thread)});
    Details.Facts.Add({"Start", FString::Format("{} into the frame", FormatMilliseconds(static_cast<double>(Selected.StartNanoseconds - Frame.StartNanoseconds) / 1.0e6))});
    Details.Facts.Add({.Label = "Duration", .Value = FormatMilliseconds(Milliseconds), .bWarning = Milliseconds > LongZoneMilliseconds});
    Details.Facts.Add({"Of frame", FString::Format("{:.1f} %", Milliseconds / FMath::Max(Frame.GetMilliseconds(), 0.001) * 100.0)});
    Details.Facts.Add({"Path", Path});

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

bool FInsights::Contains(const FTraceZone& Outer, const FTraceZone& Inner)
{
    return &Outer != &Inner && Outer.Thread == Inner.Thread && Outer.Depth < Inner.Depth && Outer.StartNanoseconds <= Inner.StartNanoseconds && Outer.EndNanoseconds >= Inner.EndNanoseconds;
}

#endif
