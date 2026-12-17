#include "Insights/Library/FInsightsLink.h"

#if !ENGINE_BUILD_SHIPPING

    #include "Application/MApplication.h"
    #include "FileSystem/Library/FFileSystem.h"
    #include "FileSystem/Library/FPath.h"
    #include "Insights/Library/FInsights.h"
    #include "Jobs/MJobSystem.h"

void FInsightsLink::Start(FInsightsData& Data, const MApplication& Application)
{
    FString Name = Application.GetTitle().IsEmpty() ? FString("Program") : Application.GetTitle();
    for (const FStringView Unsafe : {"/", "\\", ":", "*", "?", "\"", "<", ">", "|"})
    {
        Name = Name.Replace(Unsafe, "-");
    }
    Data.LinkName = FString::Format("{} {}", Name, FGuid::NewGuid().ToString().Left(8));
}

void FInsightsLink::Stop(FInsightsData& Data, MApplication& Application)
{
    Application.GetSubsystem<MJobSystem>().Wait(Data.PublishJob);
    if (Data.bPublishing)
    {
        if (const TResult<FString> Folder = GetLiveDirectory(); Folder.IsOk())
        {
            (void)FFileSystem::DeleteFile(GetLivePath(Data, Folder.GetValue()));
        }
        Data.bPublishing = false;
    }
}

void FInsightsLink::Update(FInsightsData& Data, MApplication& Application)
{
    const double Now = Application.GetRunSeconds();
    if (Now < Data.NextLinkSeconds)
    {
        return;
    }
    Data.NextLinkSeconds = Now + BeatSeconds;
    const TResult<FString> Folder = GetLiveDirectory();
    if (Folder.IsError() || FFileSystem::CreateDirectories(Folder.GetValue()).IsError())
    {
        return;
    }
    if (Data.bPanelDrawn)
    {
        Listen(Data, Folder.GetValue());
        WatchLiveFiles(Data, Folder.GetValue(), Now);
    }
    const bool bListened = IsListened(Data, Folder.GetValue(), Now);
    Publish(Data, Application, Folder.GetValue(), bListened);
}

TArray<FInsightsSession> FInsightsLink::GetSessions(const FInsightsData& Data, double Now)
{
    TArray<FInsightsSession> Sessions;
    for (const auto& [Path, Watch] : Data.LiveFiles)
    {
        if (Path.EndsWith(".tmp"))
        {
            continue;
        }
        const bool bLive = Now - Watch.ChangedSeconds <= AliveSeconds;
        const FString Base = FPath::GetBaseFileName(Path);
        FInsightsSession Session;
        Session.Name = Base.Len() > 9 ? Base.LeftChop(9) : Base;
        Session.Detail = bLive ? FString::Format("live \xC2\xB7 {}", Base.Right(8)) : FString("ended");
        Session.Path = Path;
        Session.Type = bLive ? EInsightsSessionType::Live : EInsightsSessionType::Ended;
        Session.bShown = Data.ShownPath == Path;
        Sessions.Add(MoveTemp(Session));
    }
    Sessions.Sort([](const FInsightsSession& First, const FInsightsSession& Second)
    {
        return First.Type != Second.Type ? First.Type == EInsightsSessionType::Live : First.Name < Second.Name;
    });
    return Sessions;
}

TResult<FString> FInsightsLink::GetLiveDirectory()
{
    const TResult<FString> Traces = FInsights::GetTracesDirectory();
    ENGINE_RETURN_IF_ERROR(Traces);
    return FPath::Combine(Traces.GetValue(), "Live");
}

void FInsightsLink::Listen(FInsightsData& Data, FStringView Folder)
{
    ++Data.ListeningBeats;
    const FString Text = FString::Format("{}\n{}\n{}\n", Data.LinkName, GetChannelMask(), Data.ListeningBeats);
    (void)FFileSystem::WriteTextFile(FPath::Combine(Folder, "Listening"), Text);
}

bool FInsightsLink::IsListened(FInsightsData& Data, FStringView Folder, double Now)
{
    // A stamp seen for the first time may be an old file, so only a change counts as listening
    const FString Path = FPath::Combine(Folder, "Listening");
    const TOptional<uint64> Stamp = FFileSystem::GetChangeStamp(Path);
    if (!Stamp.IsSet())
    {
        return false;
    }
    if (Data.Listening.Stamp != Stamp)
    {
        Data.Listening.ChangedSeconds = Data.Listening.Stamp.IsSet() ? Now : -AliveSeconds * 2.0;
        Data.Listening.Stamp = Stamp;
    }
    if (Now - Data.Listening.ChangedSeconds > AliveSeconds)
    {
        return false;
    }
    const TResult<FString> Text = FFileSystem::ReadTextFile(Path);
    const TArray<FString> Lines = Text.IsOk() ? Text.GetValue().Split("\n", true) : TArray<FString>();
    if (Lines.Num() < 2 || Lines[0] == Data.LinkName)
    {
        return false;
    }
    if (const TOptional<int64> Mask = Lines[1].ToInt64(); Mask.IsSet() && static_cast<uint32>(Mask.GetValue()) != GetChannelMask())
    {
        for (const ETraceChannel Channel : {ETraceChannel::Cpu, ETraceChannel::Counters, ETraceChannel::Log})
        {
            FTrace::SetChannel(Channel, (Mask.GetValue() & (1ll << static_cast<int32>(Channel))) != 0);
        }
    }
    return true;
}

void FInsightsLink::Publish(FInsightsData& Data, MApplication& Application, FStringView Folder, bool bListened)
{
    if (!MJobSystem::IsDone(Data.PublishJob))
    {
        return;
    }
    const FString LivePath = GetLivePath(Data, Folder);
    if (!bListened)
    {
        if (Data.bPublishing)
        {
            (void)FFileSystem::DeleteFile(LivePath);
            Data.bPublishing = false;
        }
        return;
    }

    // The frames are copied here; the worker writes them and swaps the file in whole
    TSharedPtr<MTraceRecording> Recording;
    FTrace::ReadFrames([&Recording](TArrayView<const FTraceFrame> Frames)
    {
        const int32 First = FMath::Max(0, Frames.Num() - PublishedFrames);
        Recording = MakeShared<MTraceRecording>(MTraceRecording::FromFrames(TArrayView<const FTraceFrame>(Frames.GetData() + First, Frames.Num() - First)));
    });
    Data.PublishJob = Application.GetSubsystem<MJobSystem>().Start(1, 1, [Recording, LivePath](int32, int32, int32)
    {
        const FString Temporary = FString::Format("{}.tmp", LivePath);
        if (Recording->Save(Temporary).IsOk())
        {
            (void)FFileSystem::Replace(Temporary, LivePath);
        }
    });
    Data.bPublishing = true;
}

void FInsightsLink::WatchLiveFiles(FInsightsData& Data, FStringView Folder, double Now)
{
    const TResult<TArray<FString>> Files = FFileSystem::ListFiles(Folder);
    if (Files.IsError())
    {
        return;
    }
    const FString Own = GetLivePath(Data, Folder);
    TMap<FString, FInsightsWatch> Watched;
    for (const FString& File : Files.GetValue())
    {
        const FString Extension = FString::Format(".{}", MTraceRecording::FileExtension);
        if ((!File.EndsWith(Extension) && !File.EndsWith(FString::Format("{}.tmp", Extension))) || File.StartsWith(Own))
        {
            continue;
        }

        // A file first seen is as old as its last change, and is removed when it stays unchanged,
        // with what a program that was killed while writing left behind
        FInsightsWatch Watch = Data.LiveFiles.FindRef(File);
        const TOptional<uint64> Stamp = FFileSystem::GetChangeStamp(File);
        if (!Watch.Stamp.IsSet())
        {
            Watch.ChangedSeconds = Now - FFileSystem::GetSecondsSinceChange(File).Get(AliveSeconds * 2.0);
        }
        else if (Watch.Stamp != Stamp)
        {
            Watch.ChangedSeconds = Now;
        }
        Watch.Stamp = Stamp;
        if (Now - Watch.ChangedSeconds > ForgetSeconds && File != Data.ShownPath)
        {
            (void)FFileSystem::DeleteFile(File);
            continue;
        }
        Watched.Add(File, Watch);
    }
    Data.LiveFiles = MoveTemp(Watched);
}

FString FInsightsLink::GetLivePath(const FInsightsData& Data, FStringView Folder)
{
    return FPath::Combine(Folder, FString::Format("{}.{}", Data.LinkName, MTraceRecording::FileExtension));
}

uint32 FInsightsLink::GetChannelMask()
{
    uint32 Mask = 0;
    for (const ETraceChannel Channel : {ETraceChannel::Cpu, ETraceChannel::Counters, ETraceChannel::Log})
    {
        Mask |= FTrace::IsChannelOn(Channel) ? 1u << static_cast<uint32>(Channel) : 0u;
    }
    return Mask;
}

#endif
