#include "Application/Insights/Libraries/LInsightsLibrary.h"

#include "Application/Insights/Libraries/LInsightsLinkLibrary.h"
#include "Application/Insights/Libraries/LInsightsStatsLibrary.h"
#include "Core/FileSystem/Libraries/LFileSystemLibrary.h"
#include "Core/FileSystem/Libraries/LPathLibrary.h"
#include "Platform/Libraries/LPlatformPathsLibrary.h"

TOptional<FString> LInsightsLibrary::Update(FInsightsData& Data, MJobSystem& Jobs, double Now)
{
    Refresh(Data, Now);
    LInsightsLinkLibrary::Update(Data, Jobs, Now);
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

void LInsightsLibrary::MarkPanelDrawn(FInsightsData& Data)
{
    Data.bPanelDrawn = true;
}

TArray<FInsightsSession> LInsightsLibrary::GetSessions(const FInsightsData& Data, double Now)
{
    TArray<FInsightsSession> Sessions;
    FInsightsSession ThisProgram;
    ThisProgram.Name = FString::Format("{} \xC2\xB7 this program", Data.Program);
    ThisProgram.Detail = Data.ShownPath.IsEmpty() && Data.bFollowing ? FString("recording") : FString("live");
    ThisProgram.Type = EInsightsSessionType::ThisProgram;
    ThisProgram.bShown = Data.ShownPath.IsEmpty();
    Sessions.Add(MoveTemp(ThisProgram));
    Sessions.Append(LInsightsLinkLibrary::GetSessions(Data, Now));
    for (const FString& File : Data.SavedTraces)
    {
        FInsightsSession Saved;
        Saved.Name = LPathLibrary::GetBaseFileName(File);
        Saved.Detail = "saved trace";
        Saved.Path = File;
        Saved.Type = EInsightsSessionType::Saved;
        Saved.bShown = Data.ShownPath == File;
        Sessions.Add(MoveTemp(Saved));
    }
    return Sessions;
}

TResult<void> LInsightsLibrary::ShowSession(FInsightsData& Data, const FInsightsSession& Session)
{
    if (Session.Type == EInsightsSessionType::ThisProgram)
    {
        ShowLiveTrace(Data);
        return {};
    }
    return OpenTrace(Data, Session.Path);
}

TResult<void> LInsightsLibrary::OpenTrace(FInsightsData& Data, FStringView Path)
{
    FString File(Path);
    if (!LFileSystemLibrary::IsFile(File))
    {
        if (const TResult<FString> Folder = GetTracesDirectory(); Folder.IsOk())
        {
            File = LPathLibrary::Combine(Folder.GetValue(), Path);
        }
    }
    TResult<MTraceRecording> Opened = MTraceRecording::Open(File);
    ENGINE_RETURN_IF_ERROR(Opened);
    const bool bLive = !Data.LiveDirectory.IsEmpty() && LPathLibrary::IsSame(LPathLibrary::GetDirectory(File), Data.LiveDirectory);
    Show(Data, Opened.StealValue(), File, bLive);
    Data.ShownStamp = LFileSystemLibrary::GetChangeStamp(File);
    return {};
}

void LInsightsLibrary::ShowLiveTrace(FInsightsData& Data)
{
    Show(Data, MTraceRecording::Capture(), "", false);
}

void LInsightsLibrary::OpenTraceDialog(FInsightsData& Data, MWindow& Window)
{
    const TResult<FString> Folder = GetTracesDirectory();
    Data.OpenDialog.OpenFile(Window, "Traces", MTraceRecording::FileExtension, Folder.IsOk() ? FStringView(Folder.GetValue()) : FStringView());
}

void LInsightsLibrary::ToggleFollowing(FInsightsData& Data)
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

FString LInsightsLibrary::GetShownName(const FInsightsData& Data)
{
    if (Data.ShownPath.IsEmpty())
    {
        return Data.Program;
    }
    return LPathLibrary::GetFileName(Data.ShownPath);
}

bool LInsightsLibrary::CanFollow(const FInsightsData& Data)
{
    return Data.ShownPath.IsEmpty() || Data.bShownLive;
}

TArray<FInsightsChannel> LInsightsLibrary::GetChannels()
{
    // Frames are always recorded, so they have no channel to switch
    FInsightsChannel Frames;
    Frames.Name = "Frames";
    Frames.Cost = "always";
    Frames.bOn = true;

    TArray<FInsightsChannel> Channels;
    Channels.Add(Frames);
    Channels.Add(MakeChannel("CPU", ETraceChannel::Cpu));
    Channels.Add(MakeChannel("Counters", ETraceChannel::Counters));
    Channels.Add(MakeChannel("Log", ETraceChannel::Log));
    Channels.Add(MakeChannel("GPU", ETraceChannel::Gpu));
    return Channels;
}

FInsightsChannel LInsightsLibrary::MakeChannel(FStringView Name, ETraceChannel Channel)
{
    FInsightsChannel Row;
    Row.Name = Name;
    Row.Cost = "low";
    Row.Channel = Channel;
    Row.bOn = LTraceLibrary::IsChannelOn(Channel);
    return Row;
}

TResult<FString> LInsightsLibrary::GetTracesDirectory()
{
    const TResult<FString> UserData = LPlatformPathsLibrary::GetEngineUserDirectory();
    ENGINE_RETURN_IF_ERROR(UserData);
    return LPathLibrary::Combine(UserData.GetValue(), "Traces");
}

TResult<FString> LInsightsLibrary::SaveTrace(FInsightsData& Data)
{
    TakeFrames(Data);
    const TArrayView<const FTraceFrame> Frames = GetFrames(Data);
    if (Frames.IsEmpty())
    {
        return MakeError("There are no frames to save yet.");
    }
    const TResult<FString> Folder = GetTracesDirectory();
    ENGINE_RETURN_IF_ERROR(Folder);
    ENGINE_RETURN_IF_ERROR(LFileSystemLibrary::CreateDirectories(Folder.GetValue()));

    // Named by the frames it holds, such as Frames-1200-1799.mtrace
    const FString Base = FString::Format("Frames-{}-{}", Frames[0].Index, Frames[Frames.Num() - 1].Index);
    FString Path = LPathLibrary::Combine(Folder.GetValue(), FString::Format("{}.{}", Base, MTraceRecording::FileExtension));
    for (int32 Copy = 2; LFileSystemLibrary::Exists(Path); ++Copy)
    {
        Path = LPathLibrary::Combine(Folder.GetValue(), FString::Format("{} {}.{}", Base, Copy, MTraceRecording::FileExtension));
    }
    ENGINE_RETURN_IF_ERROR(Data.Shown->Save(Path));
    return Path;
}

TResult<FString> LInsightsLibrary::ExportTrace(FInsightsData& Data)
{
    TakeFrames(Data);
    const TArrayView<const FTraceFrame> Frames = GetFrames(Data);
    if (Frames.IsEmpty())
    {
        return MakeError("There are no frames to export yet.");
    }
    const TResult<FString> Folder = GetTracesDirectory();
    ENGINE_RETURN_IF_ERROR(Folder);
    ENGINE_RETURN_IF_ERROR(LFileSystemLibrary::CreateDirectories(Folder.GetValue()));
    const FString Base = Data.ShownPath.IsEmpty() || Data.bShownLive ? FString::Format("Frames-{}-{}", Frames[0].Index, Frames[Frames.Num() - 1].Index) : LPathLibrary::GetBaseFileName(Data.ShownPath);
    const FString Path = LPathLibrary::Combine(Folder.GetValue(), FString::Format("{}.json", Base));
    ENGINE_RETURN_IF_ERROR(Data.Shown->ExportChromeTrace(Path));
    return Path;
}

TArrayView<const FTraceFrame> LInsightsLibrary::GetFrames(const FInsightsData& Data)
{
    return Data.Shown.IsValid() ? Data.Shown->GetFrames() : TArrayView<const FTraceFrame>();
}

const FTraceFrame* LInsightsLibrary::GetSelectedFrame(const FInsightsData& Data)
{
    const int32 Place = GetSelectedPlace(Data);
    return Place != IndexNone ? &GetFrames(Data)[Place] : nullptr;
}

void LInsightsLibrary::SelectFrame(FInsightsData& Data, uint64 Index)
{
    if (Index != Data.SelectedFrameIndex)
    {
        Data.SelectedZone = IndexNone;
        Data.Zoom = 1.0;
    }
    Data.SelectedFrameIndex = Index;
    Data.bFollowing = false;
}

void LInsightsLibrary::SelectNextHitch(FInsightsData& Data)
{
    const TArrayView<const FTraceFrame> Frames = GetFrames(Data);
    const int32 Selected = GetSelectedPlace(Data);
    for (int32 Step = 1; Step <= Frames.Num(); ++Step)
    {
        const FTraceFrame& Frame = Frames[(Selected + Step) % Frames.Num()];
        if (LInsightsStatsLibrary::GetFrameSpeed(Frame.GetMilliseconds()) == EFrameSpeed::Hitch)
        {
            SelectFrame(Data, Frame.Index);
            return;
        }
    }
}

void LInsightsLibrary::SelectZone(FInsightsData& Data, int32 Zone)
{
    if (const FTraceFrame* const Frame = GetSelectedFrame(Data))
    {
        Data.SelectedFrameIndex = Frame->Index;
        Data.SelectedZone = Frame->Zones.IsValidIndex(Zone) ? Zone : IndexNone;
        Data.bFollowing = false;
    }
}

void LInsightsLibrary::HighlightTimer(FInsightsData& Data, FStringView Name)
{
    Data.HighlightedTimer = Name == Data.HighlightedTimer ? FString() : FString(Name);
}

void LInsightsLibrary::SetTimersOverFrames(FInsightsData& Data, bool bOverFrames)
{
    Data.bTimersOverFrames = bOverFrames;
}

void LInsightsLibrary::Zoom(FInsightsData& Data, double Factor, TOptional<double> Around)
{
    const FTraceFrame* const Frame = GetSelectedFrame(Data);
    if (Frame == nullptr)
    {
        return;
    }
    // The point Around stays at the same place across the window
    const FInsightsWindow Window = GetWindow(Data, *Frame);
    const double Point = Around.IsSet() ? Around.GetValue() : GetFocus(Data, *Frame);
    const double NewZoom = LMathLibrary::Clamp(Data.Zoom * Factor, 1.0, MaxZoom);
    const double Width = Window.End - Window.Start;
    const double NewWidth = GetSpanMilliseconds(*Frame) / NewZoom;
    const double Fraction = Around.IsSet() && Width > 0.0 ? (Point - Window.Start) / Width : 0.5;
    Data.Zoom = NewZoom;
    Data.WindowCenter = Point - Fraction * NewWidth + NewWidth * 0.5;
}

void LInsightsLibrary::FitFrame(FInsightsData& Data)
{
    Data.Zoom = 1.0;
}

void LInsightsLibrary::Pan(FInsightsData& Data, int32 Direction)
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

double LInsightsLibrary::GetSpanMilliseconds(const FTraceFrame& Frame)
{
    uint64 End = Frame.EndNanoseconds;
    for (const FTraceZone& Zone : Frame.Zones)
    {
        End = LMathLibrary::Max(End, Zone.EndNanoseconds);
    }
    return static_cast<double>(End - Frame.StartNanoseconds) / 1.0e6;
}

FInsightsWindow LInsightsLibrary::GetWindow(const FInsightsData& Data, const FTraceFrame& Frame)
{
    const double Length = LMathLibrary::Max(GetSpanMilliseconds(Frame), 0.001);
    if (Data.Zoom <= 1.0)
    {
        return FInsightsWindow(0.0, Length);
    }
    const double Width = Length / Data.Zoom;
    const double Center = LMathLibrary::Clamp(Data.WindowCenter, Width * 0.5, Length - Width * 0.5);
    return FInsightsWindow(Center - Width * 0.5, Center + Width * 0.5);
}

void LInsightsLibrary::Show(FInsightsData& Data, MTraceRecording Recording, FStringView Path, bool bLive)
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

void LInsightsLibrary::Refresh(FInsightsData& Data, double Now)
{
    // It copies every frame of the history and reads a folder, so a closed panel must not cost that
    if (Data.bPanelDrawn && Now >= Data.NextRefreshSeconds)
    {
        Data.NextRefreshSeconds = Now + 0.25;
        TakeFrames(Data);
        ListSavedTraces(Data);
    }
}

void LInsightsLibrary::ListSavedTraces(FInsightsData& Data)
{
    Data.SavedTraces.Clear();
    const TResult<FString> Folder = GetTracesDirectory();
    const TResult<TArray<FString>> Files = Folder.IsOk() ? LFileSystemLibrary::ListFiles(Folder.GetValue()) : TResult<TArray<FString>>(Folder.GetError());
    if (Files.IsError())
    {
        return;
    }
    const FString Extension = FString::Format(".{}", MTraceRecording::FileExtension);
    for (int32 Index = Files->Num() - 1; Index >= 0; --Index)
    {
        if (const FString& File = (*Files)[Index]; File.EndsWith(Extension))
        {
            Data.SavedTraces.Add(File);
        }
    }
}

void LInsightsLibrary::TakeFrames(FInsightsData& Data)
{
    if (!Data.bFollowing)
    {
        return;
    }
    if (Data.ShownPath.IsEmpty())
    {
        Data.Shown = MakeShared<MTraceRecording>(MTraceRecording::Capture());
    }
    else if (const TOptional<uint64> Stamp = LFileSystemLibrary::GetChangeStamp(Data.ShownPath); Stamp.IsSet() && Stamp != Data.ShownStamp)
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

int32 LInsightsLibrary::GetSelectedPlace(const FInsightsData& Data)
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

double LInsightsLibrary::GetFocus(const FInsightsData& Data, const FTraceFrame& Frame)
{
    if (Frame.Zones.IsValidIndex(Data.SelectedZone))
    {
        const FTraceZone& Zone = Frame.Zones[Data.SelectedZone];
        return static_cast<double>((Zone.StartNanoseconds + Zone.EndNanoseconds) / 2 - Frame.StartNanoseconds) / 1.0e6;
    }
    const FInsightsWindow Window = GetWindow(Data, Frame);
    return (Window.Start + Window.End) * 0.5;
}
