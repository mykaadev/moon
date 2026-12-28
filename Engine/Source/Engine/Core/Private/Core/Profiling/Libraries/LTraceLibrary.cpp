#include "Core/Profiling/Libraries/LTraceLibrary.h"

#include "Core/Containers/Types/TMap.h"
#include "Core/Math/Libraries/LMathLibrary.h"
#include "Core/Misc/Libraries/LCheckLibrary.h"
#include "Core/Misc/Libraries/LSystemLibrary.h"
#include "Core/Strings/Types/FString.h"
#include "Core/Templates/Types/TUniquePtr.h"

MMutex LTraceLibrary::Mutex;
TArray<FTraceFrame> LTraceLibrary::Frames;
FTraceFrame LTraceLibrary::Current;
TAtomic<bool> LTraceLibrary::bIsRecording = !ENGINE_BUILD_SHIPPING;
TAtomic<int32> LTraceLibrary::NextThreadNumber = 1;
TAtomic<uint32> LTraceLibrary::ChannelMask = 0xFFFFFFFFu;
thread_local const char* LTraceLibrary::OpenNames[LTraceLibrary::MaxDepth] = {};
thread_local uint64 LTraceLibrary::OpenStarts[LTraceLibrary::MaxDepth] = {};
thread_local int32 LTraceLibrary::OpenCount = 0;
thread_local int32 LTraceLibrary::ThreadNumber = -1;

double FTraceFrame::GetMilliseconds() const
{
    return static_cast<double>(EndNanoseconds - StartNanoseconds) / 1.0e6;
}

double FTraceZone::GetMilliseconds() const
{
    return static_cast<double>(EndNanoseconds - StartNanoseconds) / 1.0e6;
}

TArray<FTraceTimer> LTraceLibrary::ComputeTimers(TArrayView<const FTraceFrame> SomeFrames)
{
    TArray<FTraceTimer> Timers;
    TMap<FStringView, int32> Places;
    TArray<const FTraceZone*> Zones;
    TArray<uint64> Children;
    TArray<int32> Open;
    for (const FTraceFrame& Frame : SomeFrames)
    {
        // By thread and by when they began, so a zone comes after the one that it is in
        Zones.Clear();
        for (const FTraceZone& Zone : Frame.Zones)
        {
            Zones.Add(&Zone);
        }
        Zones.Sort([](const FTraceZone* First, const FTraceZone* Second)
        {
            if (First->Thread != Second->Thread)
            {
                return First->Thread < Second->Thread;
            }
            if (First->StartNanoseconds != Second->StartNanoseconds)
            {
                return First->StartNanoseconds < Second->StartNanoseconds;
            }
            return First->Depth != Second->Depth ? First->Depth < Second->Depth : First->EndNanoseconds < Second->EndNanoseconds;
        });

        // The time of the zones that are directly in each. Open has the last zone of each depth, down to the current one
        Children.Clear();
        Children.SetNum(Zones.Num(), 0);
        Open.Clear();
        for (int32 Index = 0; Index < Zones.Num(); ++Index)
        {
            const FTraceZone& Zone = *Zones[Index];
            while (!Open.IsEmpty() && (Zones[Open.Last()]->Thread != Zone.Thread || Zones[Open.Last()]->Depth >= Zone.Depth))
            {
                Open.Pop();
            }
            if (!Open.IsEmpty() && Zones[Open.Last()]->Depth + 1 == Zone.Depth && Zones[Open.Last()]->EndNanoseconds >= Zone.EndNanoseconds)
            {
                Children[Open.Last()] += Zone.EndNanoseconds - Zone.StartNanoseconds;
            }
            Open.Add(Index);
        }

        for (int32 Index = 0; Index < Zones.Num(); ++Index)
        {
            const FStringView Name(Zones[Index]->Name);
            const int32* const Place = Places.Find(Name);
            if (Place == nullptr)
            {
                Places.Add(Name, Timers.Num());
                FTraceTimer NewTimer;
                NewTimer.Name = Name;
                Timers.Add(NewTimer);
            }
            FTraceTimer& Timer = Place != nullptr ? Timers[*Place] : Timers.Last();
            const uint64 Duration = Zones[Index]->EndNanoseconds - Zones[Index]->StartNanoseconds;
            const double Inclusive = static_cast<double>(Duration) / 1.0e6;
            Timer.Count += 1;
            Timer.InclusiveMilliseconds += Inclusive;
            Timer.ExclusiveMilliseconds += static_cast<double>(Duration - LMathLibrary::Min(Children[Index], Duration)) / 1.0e6;
            Timer.MaxMilliseconds = LMathLibrary::Max(Timer.MaxMilliseconds, Inclusive);
        }
    }
    Timers.Sort([](const FTraceTimer& First, const FTraceTimer& Second)
    {
        return First.InclusiveMilliseconds > Second.InclusiveMilliseconds;
    });
    return Timers;
}

TArray<FTraceTimer> LTraceLibrary::ComputeTimers(const FTraceFrame& Frame)
{
    return ComputeTimers(TArrayView<const FTraceFrame>(&Frame, 1));
}

void LTraceLibrary::BeginFrame()
{
    const uint64 Time = Now();
    const MScopeLock Lock(Mutex);

    // The thread that marks frames is thread 0
    ThreadNumber = 0;
    if (Current.Index > 0 && bIsRecording)
    {
        Current.EndNanoseconds = Time;
        if (Frames.Num() >= MaxFrames)
        {
            Frames.RemoveAt(0);
        }
        Frames.Add(MoveTemp(Current));
    }
    // Log lines from before the first frame, such as loading, go into the first frame
    TArray<FTraceMessage> Startup = Current.Index == 0 ? MoveTemp(Current.Messages) : TArray<FTraceMessage>();
    const uint64 NextIndex = Current.Index + 1;
    Current = FTraceFrame();
    Current.Index = NextIndex;
    Current.Messages = MoveTemp(Startup);
    Current.StartNanoseconds = Time;
}

const char* LTraceLibrary::KeepName(FStringView Text)
{
    // Each text has its own place in memory, which stays when the map grows
    static TMap<FString, TUniquePtr<FString>> Names;
    const MScopeLock Lock(Mutex);
    if (const TUniquePtr<FString>* const Known = Names.Find(Text))
    {
        return (*Known)->GetCStr();
    }
    TUniquePtr<FString> Name = MakeUnique<FString>(Text);
    const char* const Letters = Name->GetCStr();
    Names.Add(FString(Text), MoveTemp(Name));
    return Letters;
}

void LTraceLibrary::BeginZone(const char* Name)
{
    ENGINE_CHECKF(OpenCount < MaxDepth, "Trace zones are nested deeper than {}.", MaxDepth);
    // An off channel keeps the nesting but records nothing
    OpenNames[OpenCount] = IsChannelOn(ETraceChannel::Cpu) ? Name : nullptr;
    OpenStarts[OpenCount] = Now();
    ++OpenCount;
}

void LTraceLibrary::EndZone()
{
    ENGINE_CHECKF(OpenCount > 0, "A trace zone ended that never began.");
    --OpenCount;
    if (!bIsRecording || OpenNames[OpenCount] == nullptr)
    {
        return;
    }

    FTraceZone Zone;
    Zone.Name = OpenNames[OpenCount];
    Zone.StartNanoseconds = OpenStarts[OpenCount];
    Zone.EndNanoseconds = Now();
    Zone.Depth = OpenCount;
    Zone.Thread = GetThreadNumber();

    const MScopeLock Lock(Mutex);
    Current.Zones.Add(Zone);
}

void LTraceLibrary::AddParts(uint64 StartNanoseconds, TArrayView<const FTracePart> Parts)
{
    if (!bIsRecording || !IsChannelOn(ETraceChannel::Cpu))
    {
        return;
    }

    // Where the next part of each depth begins, and where it ends at the latest: with the part that it is in
    uint64 Starts[MaxDepth + 1];
    uint64 Ends[MaxDepth + 1];
    Starts[0] = StartNanoseconds;
    Ends[0] = Now();
    const MScopeLock Lock(Mutex);
    for (const FTracePart& Part : Parts)
    {
        ENGINE_CHECKF(Part.Depth >= 0 && Part.Depth < MaxDepth, "The trace part {} has the depth {}.", Part.Name, Part.Depth);
        FTraceZone Zone;
        Zone.Name = Part.Name;
        Zone.StartNanoseconds = Starts[Part.Depth];
        Zone.EndNanoseconds = LMathLibrary::Min(Zone.StartNanoseconds + static_cast<uint64>(static_cast<double>(LMathLibrary::Max(Part.Milliseconds, 0.0f)) * 1.0e6), Ends[Part.Depth]);
        Zone.Depth = OpenCount + Part.Depth;
        Zone.Thread = GetThreadNumber();
        Starts[Part.Depth] = Zone.EndNanoseconds;
        Starts[Part.Depth + 1] = Zone.StartNanoseconds;
        Ends[Part.Depth + 1] = Zone.EndNanoseconds;
        Current.Zones.Add(Zone);
    }
}

void LTraceLibrary::AddGpuZone(uint64 FrameIndex, const char* Name, uint64 StartNanoseconds, uint64 EndNanoseconds, int32 Depth)
{
    if (!bIsRecording || !IsChannelOn(ETraceChannel::Gpu))
    {
        return;
    }
    FTraceZone Zone;
    Zone.Name = Name;
    Zone.StartNanoseconds = StartNanoseconds;
    Zone.EndNanoseconds = EndNanoseconds;
    Zone.Depth = Depth;
    Zone.Thread = GpuThread;
    const MScopeLock Lock(Mutex);
    if (Current.Index == FrameIndex)
    {
        Current.Zones.Add(Zone);
        return;
    }
    // The GPU finishes a frame after the CPU has moved on
    for (int32 Index = Frames.Num() - 1; Index >= 0; --Index)
    {
        if (Frames[Index].Index == FrameIndex)
        {
            Frames[Index].Zones.Add(Zone);
            return;
        }
    }
}

uint64 LTraceLibrary::GetFrameIndex()
{
    const MScopeLock Lock(Mutex);
    return Current.Index;
}

void LTraceLibrary::Counter(const char* Name, double Value)
{
    if (!bIsRecording || !IsChannelOn(ETraceChannel::Counters))
    {
        return;
    }
    const MScopeLock Lock(Mutex);
    Current.Counters.Add(FTraceCounter(Name, Value));
}

void LTraceLibrary::Message(ELogLevel Level, FStringView Category, FStringView Text)
{
    if (!bIsRecording || !IsChannelOn(ETraceChannel::Log))
    {
        return;
    }
    const MScopeLock Lock(Mutex);
    FTraceMessage Message;
    Message.Category = FString(Category);
    Message.Level = Level;
    Message.Text = FString(Text);
    Current.Messages.Add(MoveTemp(Message));
}

void LTraceLibrary::SetChannel(ETraceChannel Channel, bool bOn)
{
    const uint32 Bit = 1u << static_cast<uint32>(Channel);
    const uint32 Mask = ChannelMask.Load();
    ChannelMask = bOn ? (Mask | Bit) : (Mask & ~Bit);
}

void LTraceLibrary::SetRecording(bool bRecording)
{
    bIsRecording = bRecording;
}

void LTraceLibrary::ReadFrames(const TFunction<void(TArrayView<const FTraceFrame>)>& Visitor)
{
    const MScopeLock Lock(Mutex);
    Visitor(TArrayView<const FTraceFrame>(Frames.GetData(), Frames.Num()));
}

void LTraceLibrary::Clear()
{
    const MScopeLock Lock(Mutex);
    Frames.Clear();
}

uint64 LTraceLibrary::Now()
{
    static const uint64 Start = LSystemLibrary::GetMonotonicNanoseconds();
    return LSystemLibrary::GetMonotonicNanoseconds() - Start;
}

int32 LTraceLibrary::GetThreadNumber()
{
    if (ThreadNumber < 0)
    {
        ThreadNumber = NextThreadNumber.FetchAdd(1);
    }
    return ThreadNumber;
}
