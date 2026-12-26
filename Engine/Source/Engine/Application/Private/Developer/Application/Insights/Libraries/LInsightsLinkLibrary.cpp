#include "Application/Insights/Libraries/LInsightsLinkLibrary.h"

#include "Application/Insights/Libraries/LInsightsLibrary.h"
#include "Core/FileSystem/Libraries/LFileSystemLibrary.h"
#include "Core/FileSystem/Libraries/LPathLibrary.h"
#include "Core/Jobs/Objects/MJobSystem.h"

void LInsightsLinkLibrary::Start(FInsightsData& Data, const FString& Program, FStringView LiveDirectory)
{
    Data.Program = Program;
    Data.LiveDirectory = FString(LiveDirectory);
    FString Name = Program.IsEmpty() ? FString("Program") : Program;
    for (const FStringView Unsafe : {"/", "\\", ":", "*", "?", "\"", "<", ">", "|"})
    {
        Name = Name.Replace(Unsafe, "-");
    }
    Data.LinkName = FString::Format("{} {}", Name, FGuid::NewGuid().ToString().Left(8));
}

void LInsightsLinkLibrary::Stop(FInsightsData& Data, MJobSystem& Jobs)
{
    Jobs.Wait(Data.PublishJob);
    if (Data.bPublishing)
    {
        (void)LFileSystemLibrary::DeleteFile(GetLivePath(Data, Data.LiveDirectory));
        Data.bPublishing = false;
    }
}

void LInsightsLinkLibrary::Update(FInsightsData& Data, MJobSystem& Jobs, double Now)
{
    if (Now < Data.NextLinkSeconds)
    {
        return;
    }
    Data.NextLinkSeconds = Now + BeatSeconds;
    if (Data.LiveDirectory.IsEmpty() || LFileSystemLibrary::CreateDirectories(Data.LiveDirectory).IsError())
    {
        return;
    }

    // All programs write the same file, so it is read before this one writes over what another wrote
    const bool bListened = IsListened(Data, Data.LiveDirectory, Now);
    if (Data.bPanelDrawn)
    {
        Listen(Data, Data.LiveDirectory);
        WatchLiveFiles(Data, Data.LiveDirectory, Now);
    }
    Publish(Data, Jobs, Data.LiveDirectory, bListened);
}

TArray<FInsightsSession> LInsightsLinkLibrary::GetSessions(const FInsightsData& Data, double Now)
{
    TArray<FInsightsSession> Sessions;
    for (const auto& [Path, Watch] : Data.LiveFiles)
    {
        if (Path.EndsWith(".tmp"))
        {
            continue;
        }
        const bool bLive = Now - Watch.ChangedSeconds <= AliveSeconds;
        const FString Base = LPathLibrary::GetBaseFileName(Path);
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

TResult<FString> LInsightsLinkLibrary::GetLiveDirectory()
{
    const TResult<FString> Traces = LInsightsLibrary::GetTracesDirectory();
    ENGINE_RETURN_IF_ERROR(Traces);
    return LPathLibrary::Combine(Traces.GetValue(), "Live");
}

void LInsightsLinkLibrary::Listen(FInsightsData& Data, FStringView Folder)
{
    ++Data.ListeningBeats;
    Data.SharedChannels = GetChannelMask();
    const FString Text = FString::Format("{}\n{}\n{}\n", Data.LinkName, *Data.SharedChannels, Data.ListeningBeats);
    (void)LFileSystemLibrary::WriteTextFile(LPathLibrary::Combine(Folder, "Listening"), Text);
}

bool LInsightsLinkLibrary::IsListened(FInsightsData& Data, FStringView Folder, double Now)
{
    const TResult<FString> Text = LFileSystemLibrary::ReadTextFile(LPathLibrary::Combine(Folder, "Listening"));
    const TArray<FString> Lines = Text.IsOk() ? Text.GetValue().Split("\n", true) : TArray<FString>();
    if (Lines.Num() >= 2 && Lines[0] != Data.LinkName && *Text != Data.Heard)
    {
        // What is seen for the first time may be an old file, so only a change counts as listening
        if (!Data.Heard.IsEmpty())
        {
            Data.HeardSeconds = Now;
            TakeChannels(Data, Lines[1]);
        }
        Data.Heard = *Text;
    }
    return Data.HeardSeconds.IsSet() && Now - *Data.HeardSeconds <= AliveSeconds;
}

void LInsightsLinkLibrary::TakeChannels(FInsightsData& Data, FStringView Text)
{
    // Two programs that show the panel follow each other, so only what the other one changed is taken
    const TOptional<int64> Typed = Text.ToInt64();
    const uint32 Mask = static_cast<uint32>(Typed.Get(0));
    if (!Typed.IsSet() || (Data.bPanelDrawn && Data.SharedChannels == Mask))
    {
        return;
    }
    Data.SharedChannels = Mask;
    for (const ETraceChannel Channel : {ETraceChannel::Cpu, ETraceChannel::Counters, ETraceChannel::Log})
    {
        LTraceLibrary::SetChannel(Channel, (Mask & (1u << static_cast<uint32>(Channel))) != 0);
    }
}

void LInsightsLinkLibrary::Publish(FInsightsData& Data, MJobSystem& Jobs, FStringView Folder, bool bListened)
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
            (void)LFileSystemLibrary::DeleteFile(LivePath);
            Data.bPublishing = false;
        }
        return;
    }

    // The frames are copied here; the worker writes them and swaps the file in whole
    TSharedPtr<MTraceRecording> Recording;
    LTraceLibrary::ReadFrames([&Recording](TArrayView<const FTraceFrame> Frames)
    {
        const int32 First = LMathLibrary::Max(0, Frames.Num() - PublishedFrames);
        Recording = MakeShared<MTraceRecording>(MTraceRecording::FromFrames(TArrayView<const FTraceFrame>(Frames.GetData() + First, Frames.Num() - First)));
    });
    Data.PublishJob = Jobs.Start(1, 1, [Recording, LivePath](int32, int32, int32)
    {
        const FString Temporary = FString::Format("{}.tmp", LivePath);
        if (Recording->Save(Temporary).IsOk())
        {
            (void)LFileSystemLibrary::Replace(Temporary, LivePath);
        }
    });
    Data.bPublishing = true;
}

void LInsightsLinkLibrary::WatchLiveFiles(FInsightsData& Data, FStringView Folder, double Now)
{
    const TResult<TArray<FString>> Files = LFileSystemLibrary::ListFiles(Folder);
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

        // Removes a file that stays unchanged, as a program killed mid-write left it behind
        FInsightsWatch Watch = Data.LiveFiles.FindRef(File);
        const TOptional<uint64> Stamp = LFileSystemLibrary::GetChangeStamp(File);
        if (!Watch.Stamp.IsSet())
        {
            Watch.ChangedSeconds = Now - LFileSystemLibrary::GetSecondsSinceChange(File).Get(AliveSeconds * 2.0);
        }
        else if (Watch.Stamp != Stamp)
        {
            Watch.ChangedSeconds = Now;
        }
        Watch.Stamp = Stamp;
        if (Now - Watch.ChangedSeconds > ForgetSeconds && File != Data.ShownPath)
        {
            (void)LFileSystemLibrary::DeleteFile(File);
            continue;
        }
        Watched.Add(File, Watch);
    }
    Data.LiveFiles = MoveTemp(Watched);
}

FString LInsightsLinkLibrary::GetLivePath(const FInsightsData& Data, FStringView Folder)
{
    return LPathLibrary::Combine(Folder, FString::Format("{}.{}", Data.LinkName, MTraceRecording::FileExtension));
}

uint32 LInsightsLinkLibrary::GetChannelMask()
{
    uint32 Mask = 0;
    for (const ETraceChannel Channel : {ETraceChannel::Cpu, ETraceChannel::Counters, ETraceChannel::Log})
    {
        Mask |= LTraceLibrary::IsChannelOn(Channel) ? 1u << static_cast<uint32>(Channel) : 0u;
    }
    return Mask;
}
