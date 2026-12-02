#include "DeveloperTools/Library/FDeveloperTools.h"

#if !ENGINE_BUILD_SHIPPING

    #include "Application/MApplication.h"
    #include "DeveloperTools/MLogHistory.h"
    #include "FileSystem/Library/FFileSystem.h"
    #include "FileSystem/Library/FPath.h"
    #include "Platform/Library/FPlatformPaths.h"
    #include "Profiling/MTraceRecording.h"
    #include "Input/MInput.h"
    #include "Rendering/MRenderer.h"
    #include "UI/MUIContext.h"

void FDeveloperTools::Update(FDeveloperToolsData& Data, MApplication& Application)
{
    MUIContext& UI = Application.GetUI();
    if (Data.ToggleKey.IsSet() && Application.GetInput().WasKeyPressed(Data.ToggleKey.GetValue()))
    {
        UI.SetPanelsVisible(!UI.ArePanelsVisible());
    }
}

bool FDeveloperTools::IsMenuBarShown(const FDeveloperToolsData& Data, MApplication& Application)
{
    return Data.ToggleKey.IsSet() && Application.GetUI().ArePanelsVisible();
}

TArray<FStatRow> FDeveloperTools::GetStats(MApplication& Application)
{
    #if ENGINE_BUILD_DEBUG
    static constexpr FStringView BuildName = "Debug";
    #else
    static constexpr FStringView BuildName = "Development";
    #endif
    const float FrameRate = Application.GetFrameRate();
    const FVector2 OutputSize = Application.GetRenderer().GetOutputSize();
    TArray<FStatRow> Rows;
    Rows.Add({"Frame rate", FrameRate > 0.0f ? FString::Format("{:.0f} fps", FrameRate) : FString("measuring...")});
    Rows.Add({"Frame time", FrameRate > 0.0f ? FString::Format("{:.2f} ms", 1000.0f / FrameRate) : FString("-")});
    Rows.Add({"Frames", FString::Format("{}", Application.GetFrameCount()), true});
    Rows.Add({"Fixed step", FString::Format("{:.0f} Hz", 1.0f / Application.GetFixedDeltaTime())});
    Rows.Add({"Window", FString::Format("{:.0f} x {:.0f} px", OutputSize.X, OutputSize.Y)});
    Rows.Add({"UI scale", FString::Format("{:.2f}", Application.GetUI().GetScale())});
    Rows.Add({"Build", FString(BuildName)});
    return Rows;
}

FLogView FDeveloperTools::GetLog(const FDeveloperToolsData& Data, const MLogHistory& History)
{
    FLogView View;
    const TArray<FLogLine> Lines = History.GetLines();
    View.Total = Lines.Num();
    for (const FLogLine& Line : Lines)
    {
        const bool bLevelShown = Data.LogLevelFilter == 0 || (Data.LogLevelFilter == 1 && Line.Level >= ELogLevel::Warning) || Line.Level == ELogLevel::Error;
        if (bLevelShown && (Data.LogFilter.IsEmpty() || Line.Category.Contains(Data.LogFilter, ECaseSensitivity::Insensitive) || Line.Message.Contains(Data.LogFilter, ECaseSensitivity::Insensitive)))
        {
            View.Shown.Add(Line);
        }
    }
    return View;
}

void FDeveloperTools::SetLogFilter(FDeveloperToolsData& Data, FStringView Filter)
{
    Data.LogFilter = FString(Filter);
}

void FDeveloperTools::SetLogLevel(FDeveloperToolsData& Data, int32 Level)
{
    Data.LogLevelFilter = FMath::Clamp(Level, 0, 2);
}

void FDeveloperTools::ClearLog(MLogHistory& History)
{
    History.Clear();
}

FInsightsView FDeveloperTools::GetInsights(const FDeveloperToolsData& Data)
{
    // Copy what the panel needs, so the trace is locked only briefly; an opened file instead of the live trace
    FInsightsView View;
    View.bRecording = Data.Opened.IsValid() ? false : FTrace::IsRecording();
    View.OpenedName = Data.Opened.IsValid() ? FPath::GetFileName(Data.OpenedPath) : FString();
    const auto Read = [&Data, &View](TArrayView<const FTraceFrame> Frames)
    {
        const int32 First = FMath::Max(0, Frames.Num() - GraphFrames);
        for (int32 Index = First; Index < Frames.Num(); ++Index)
        {
            View.Milliseconds.Add(static_cast<float>(Frames[Index].GetMilliseconds()));
            View.Indices.Add(Frames[Index].Index);
        }
        for (const FTraceFrame& Frame : Frames)
        {
            if (Frame.Index == Data.SelectedFrameIndex)
            {
                View.Selected = Frame;
            }
        }
        if (View.Selected.Index == 0 && !Frames.IsEmpty())
        {
            View.Selected = Frames[Frames.Num() - 1];
        }
    };
    if (Data.Opened.IsValid())
    {
        Read(Data.Opened->GetFrames());
    }
    else
    {
        FTrace::ReadFrames(Read);
    }
    return View;
}

TArray<FString> FDeveloperTools::ListSavedTraces()
{
    TArray<FString> Names;
    if (const TResult<FString> Folder = GetTracesDirectory(); Folder.IsOk())
    {
        if (const TResult<TArray<FString>> Files = FFileSystem::ListFiles(Folder.GetValue()); Files.IsOk())
        {
            for (int32 Index = Files->Num() - 1; Index >= 0; --Index)
            {
                if ((*Files)[Index].EndsWith(FString::Format(".{}", MTraceRecording::FileExtension)))
                {
                    Names.Add(FPath::GetFileName((*Files)[Index]));
                }
            }
        }
    }
    return Names;
}

TResult<FString> FDeveloperTools::GetTracesDirectory()
{
    const TResult<FString> UserData = FPlatformPaths::GetUserDataDirectory("Engine");
    if (UserData.IsError())
    {
        return UserData.GetError();
    }
    return FPath::Combine(UserData.GetValue(), "Traces");
}

TResult<FString> FDeveloperTools::SaveTrace(const FDeveloperToolsData& Data)
{
    const TResult<FString> Folder = GetTracesDirectory();
    if (Folder.IsError())
    {
        return Folder.GetError();
    }
    if (const TResult<void> Made = FFileSystem::CreateDirectories(Folder.GetValue()); Made.IsError())
    {
        return Made.GetError();
    }

    // Named by the frames it holds, such as Frames-1200-1799.mtrace
    const MTraceRecording Live = Data.Opened.IsValid() ? MTraceRecording() : MTraceRecording::Capture();
    const MTraceRecording& Recording = Data.Opened.IsValid() ? *Data.Opened : Live;
    const TArrayView<const FTraceFrame> Frames = Recording.GetFrames();
    if (Frames.IsEmpty())
    {
        return MakeError("There are no frames to save: record some first.");
    }
    const FString Base = FString::Format("Frames-{}-{}", Frames[0].Index, Frames[Frames.Num() - 1].Index);
    FString Path = FPath::Combine(Folder.GetValue(), FString::Format("{}.{}", Base, MTraceRecording::FileExtension));
    for (int32 Copy = 2; FFileSystem::Exists(Path); ++Copy)
    {
        Path = FPath::Combine(Folder.GetValue(), FString::Format("{} {}.{}", Base, Copy, MTraceRecording::FileExtension));
    }
    if (const TResult<void> Saved = Recording.Save(Path); Saved.IsError())
    {
        return Saved.GetError();
    }
    return Path;
}

TResult<FString> FDeveloperTools::ExportTrace(const FDeveloperToolsData& Data)
{
    // Beside the opened file, or beside a new save of the live trace
    FString Source = Data.OpenedPath;
    if (!Data.Opened.IsValid())
    {
        const TResult<FString> Saved = SaveTrace(Data);
        if (Saved.IsError())
        {
            return Saved.GetError();
        }
        Source = Saved.GetValue();
    }
    const TResult<MTraceRecording> Recording = MTraceRecording::Open(Source);
    if (Recording.IsError())
    {
        return Recording.GetError();
    }
    const FString Path = FPath::Combine(FPath::GetDirectory(Source), FString::Format("{}.json", FPath::GetBaseFileName(Source)));
    if (const TResult<void> Exported = Recording->ExportChromeTrace(Path); Exported.IsError())
    {
        return Exported.GetError();
    }
    return Path;
}

TResult<void> FDeveloperTools::OpenTrace(FDeveloperToolsData& Data, FStringView Path)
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
    Data.Opened = MakeShared<MTraceRecording>(Opened.StealValue());
    Data.OpenedPath = File;
    Data.SelectedFrameIndex = 0;
    return {};
}

void FDeveloperTools::ShowLiveTrace(FDeveloperToolsData& Data)
{
    Data.Opened.Reset();
    Data.OpenedPath.Clear();
    Data.SelectedFrameIndex = 0;
}

void FDeveloperTools::ToggleRecording(FDeveloperToolsData& Data)
{
    // From an opened file, back to the live trace, recording
    if (Data.Opened.IsValid())
    {
        ShowLiveTrace(Data);
        FTrace::SetRecording(true);
        return;
    }
    const bool bRecording = FTrace::IsRecording();
    FTrace::SetRecording(!bRecording);
    if (!bRecording)
    {
        Data.SelectedFrameIndex = 0;
    }
}

void FDeveloperTools::SelectFrame(FDeveloperToolsData& Data, uint64 Index)
{
    Data.SelectedFrameIndex = Index;
    FTrace::SetRecording(false);
}

void FDeveloperTools::SelectNextHitch(FDeveloperToolsData& Data, const FInsightsView& View)
{
    // The next frame slower than the 60 fps budget, starting again from the first at the end
    TOptional<uint64> Next;
    TOptional<uint64> First;
    for (int32 Index = 0; Index < View.Indices.Num(); ++Index)
    {
        if (View.Milliseconds[Index] <= Budget60Milliseconds)
        {
            continue;
        }
        First = First.IsSet() ? First : TOptional<uint64>(View.Indices[Index]);
        if (!Next.IsSet() && View.Indices[Index] > View.Selected.Index)
        {
            Next = View.Indices[Index];
        }
    }
    if (const TOptional<uint64> Hitch = Next.IsSet() ? Next : First; Hitch.IsSet())
    {
        SelectFrame(Data, Hitch.GetValue());
    }
}

void FDeveloperTools::SelectNearbyFrame(FDeveloperToolsData& Data, const FInsightsView& View, int32 Step)
{
    const int32 Place = View.Indices.Find(View.Selected.Index);
    if (Place != IndexNone && View.Indices.IsValidIndex(Place + Step))
    {
        SelectFrame(Data, View.Indices[Place + Step]);
    }
}

void FDeveloperTools::ToggleZone(FDeveloperToolsData& Data, FStringView Name)
{
    Data.SelectedZoneName = Name.IsEmpty() || Name == Data.SelectedZoneName ? FString() : FString(Name);
}

EFrameSpeed FDeveloperTools::GetFrameSpeed(float Milliseconds)
{
    if (Milliseconds > Budget60Milliseconds)
    {
        return EFrameSpeed::Hitch;
    }
    return Milliseconds > Budget120Milliseconds ? EFrameSpeed::OverBudget : EFrameSpeed::Fast;
}

FString FDeveloperTools::FormatMilliseconds(float Milliseconds)
{
    if (Milliseconds < 1.0f)
    {
        return FString::Format("{:.0f} \xC2\xB5s", Milliseconds * 1000.0f);
    }
    return FString::Format("{:.2f} ms", Milliseconds);
}

FColor FDeveloperTools::GetZoneColor(FStringView Name)
{
    static constexpr uint32 Palette[] = {0x35567F, 0x3E6F54, 0x76592A, 0x5E4785, 0x4E5868, 0x874550, 0x3F6286, 0x57507F};
    uint64 Hash = 1469598103934665603ull;
    for (const char Character : Name)
    {
        Hash = (Hash ^ static_cast<uint8>(Character)) * 1099511628211ull;
    }
    return FColor::FromHex(Palette[Hash % 8]);
}

#endif
