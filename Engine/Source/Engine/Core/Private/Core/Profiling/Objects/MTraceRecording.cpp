#include "Core/Profiling/Objects/MTraceRecording.h"

#include "Core/FileSystem/Libraries/LFileSystemLibrary.h"
#include "Core/Json/Libraries/LJsonWriterLibrary.h"
#include "Core/Misc/Libraries/LMemoryLibrary.h"
#include "Core/Profiling/Libraries/LTraceLibrary.h"

// Writing and reading the numbers of an .mtrace file, in the machine's byte order
class LTraceFileBytesLibrary final
{
public: // Functions
    LTraceFileBytesLibrary() = delete;

    /** Adds Size bytes from Data to the end of Bytes */
    static void PutBytes(TArray<uint8>& Bytes, const void* Data, int32 Size)
    {
        if (Size <= 0)
        {
            return;
        }
        const int32 Start = Bytes.Num();
        Bytes.SetNum(Start + Size);
        LMemoryLibrary::Copy(Bytes.GetData() + Start, Data, static_cast<size_t>(Size));
    }

    /** Adds Value's bytes to Bytes */
    template <typename ValueType>
    static void Put(TArray<uint8>& Bytes, ValueType Value)
    {
        PutBytes(Bytes, &Value, static_cast<int32>(sizeof(ValueType)));
    }

    /** Reads a value at Offset and moves past it; false when the bytes end first */
    template <typename ValueType>
    [[nodiscard]] static bool Take(TArrayView<const uint8> Bytes, int32& Offset, ValueType& Value)
    {
        if (Offset < 0 || Offset + static_cast<int32>(sizeof(ValueType)) > Bytes.Num())
        {
            return false;
        }
        LMemoryLibrary::Copy(&Value, Bytes.GetData() + Offset, sizeof(ValueType));
        Offset += static_cast<int32>(sizeof(ValueType));
        return true;
    }

    /** Reads each of Values in turn and moves past them; false when the bytes end first */
    template <typename... ValueTypes>
    [[nodiscard]] static bool TakeAll(TArrayView<const uint8> Bytes, int32& Offset, ValueTypes&... Values)
    {
        return (Take(Bytes, Offset, Values) && ...);
    }

    /** Adds Text's length, then its bytes, to Bytes */
    static void PutText(TArray<uint8>& Bytes, FStringView Text)
    {
        Put<uint32>(Bytes, static_cast<uint32>(Text.Len()));
        PutBytes(Bytes, Text.GetData(), Text.Len());
    }

    /** Reads text that PutText wrote at Offset and moves past it; false when the bytes end first */
    [[nodiscard]] static bool TakeText(TArrayView<const uint8> Bytes, int32& Offset, FString& Text)
    {
        uint32 Length = 0;
        if (!Take(Bytes, Offset, Length) || Length > static_cast<uint32>(Bytes.Num() - Offset))
        {
            return false;
        }
        Text = FString(FStringView(reinterpret_cast<const char*>(Bytes.GetData() + Offset), static_cast<int32>(Length)));
        Offset += static_cast<int32>(Length);
        return true;
    }

    /** Reads one frame of Format at Offset, advancing past it; false when the bytes end first */
    [[nodiscard]] static bool TakeFrame(TArrayView<const uint8> Bytes, int32& Offset, uint32 Format, TArrayView<const char* const> Names, FTraceFrame& Frame)
    {
        const auto NameAt = [Names](uint32 Index) -> const char*
        {
            return Index < static_cast<uint32>(Names.Num()) ? Names[static_cast<int32>(Index)] : "";
        };
        uint32 Count = 0;
        if (!TakeAll(Bytes, Offset, Frame.Index, Frame.StartNanoseconds, Frame.EndNanoseconds, Count))
        {
            return false;
        }
        for (uint32 Index = 0; Index < Count; ++Index)
        {
            FTraceZone Zone;
            uint32 Name = 0;
            if (!TakeAll(Bytes, Offset, Name, Zone.StartNanoseconds, Zone.EndNanoseconds, Zone.Depth, Zone.Thread))
            {
                return false;
            }
            Zone.Name = NameAt(Name);
            Frame.Zones.Add(Zone);
        }
        if (!Take(Bytes, Offset, Count))
        {
            return false;
        }
        for (uint32 Index = 0; Index < Count; ++Index)
        {
            FTraceCounter Counter;
            uint32 Name = 0;
            if (!TakeAll(Bytes, Offset, Name, Counter.Value))
            {
                return false;
            }
            Counter.Name = NameAt(Name);
            Frame.Counters.Add(Counter);
        }

        // Format 1 has no log lines
        Count = 0;
        if (Format >= 2 && !Take(Bytes, Offset, Count))
        {
            return false;
        }
        for (uint32 Index = 0; Index < Count; ++Index)
        {
            FTraceMessage Message;
            uint8 Level = 0;
            if (!Take(Bytes, Offset, Level) || Level > static_cast<uint8>(ELogLevel::Error) || !TakeText(Bytes, Offset, Message.Category) || !TakeText(Bytes, Offset, Message.Text))
            {
                return false;
            }
            Message.Level = static_cast<ELogLevel>(Level);
            Frame.Messages.Add(MoveTemp(Message));
        }
        return true;
    }
};

// The first bytes of an .mtrace file, and its format
static constexpr char TraceFileMagic[8] = {'M', 'T', 'R', 'A', 'C', 'E', '\0', '\0'};
static constexpr uint32 TraceFileFormat = 2;

// The oldest format this program reads; format 1 has no log lines
static constexpr uint32 OldestTraceFileFormat = 1;

MTraceRecording MTraceRecording::Capture()
{
    MTraceRecording Recording;
    LTraceLibrary::ReadFrames([&Recording](TArrayView<const FTraceFrame> Frames)
    { Recording = FromFrames(Frames); });
    return Recording;
}

MTraceRecording MTraceRecording::FromFrames(TArrayView<const FTraceFrame> Frames)
{
    MTraceRecording Recording;
    for (const FTraceFrame& Frame : Frames)
    {
        FTraceFrame Copy = Frame;
        for (FTraceZone& Zone : Copy.Zones)
        {
            Zone.Name = Recording.Keep(Zone.Name != nullptr ? FStringView(Zone.Name) : FStringView());
        }
        for (FTraceCounter& Counter : Copy.Counters)
        {
            Counter.Name = Recording.Keep(Counter.Name != nullptr ? FStringView(Counter.Name) : FStringView());
        }
        Recording.Frames.Add(MoveTemp(Copy));
    }
    return Recording;
}

const char* MTraceRecording::Keep(FStringView Name)
{
    if (const int32* const Found = NameIndices.Find(Name))
    {
        return Names[*Found]->GetCStr();
    }
    Names.Add(MakeUnique<FString>(Name));
    NameIndices.Add(*Names.Last(), Names.Num() - 1);
    return Names.Last()->GetCStr();
}

TArray<uint8> MTraceRecording::Write() const
{
    // The magic and format, the names, then each frame with its zones and counters, names as indices
    TArray<uint8> Bytes;
    LTraceFileBytesLibrary::PutBytes(Bytes, TraceFileMagic, static_cast<int32>(sizeof(TraceFileMagic)));
    LTraceFileBytesLibrary::Put<uint32>(Bytes, TraceFileFormat);
    LTraceFileBytesLibrary::Put<uint32>(Bytes, static_cast<uint32>(Names.Num()));
    for (const TUniquePtr<FString>& Name : Names)
    {
        LTraceFileBytesLibrary::PutText(Bytes, *Name);
    }
    const auto IndexOf = [this](const char* Name)
    {
        const int32* const Found = NameIndices.Find(Name != nullptr ? FStringView(Name) : FStringView());
        return Found != nullptr ? static_cast<uint32>(*Found) : 0u;
    };
    LTraceFileBytesLibrary::Put<uint32>(Bytes, static_cast<uint32>(Frames.Num()));
    for (const FTraceFrame& Frame : Frames)
    {
        LTraceFileBytesLibrary::Put<uint64>(Bytes, Frame.Index);
        LTraceFileBytesLibrary::Put<uint64>(Bytes, Frame.StartNanoseconds);
        LTraceFileBytesLibrary::Put<uint64>(Bytes, Frame.EndNanoseconds);
        LTraceFileBytesLibrary::Put<uint32>(Bytes, static_cast<uint32>(Frame.Zones.Num()));
        for (const FTraceZone& Zone : Frame.Zones)
        {
            LTraceFileBytesLibrary::Put<uint32>(Bytes, IndexOf(Zone.Name));
            LTraceFileBytesLibrary::Put<uint64>(Bytes, Zone.StartNanoseconds);
            LTraceFileBytesLibrary::Put<uint64>(Bytes, Zone.EndNanoseconds);
            LTraceFileBytesLibrary::Put<int32>(Bytes, Zone.Depth);
            LTraceFileBytesLibrary::Put<int32>(Bytes, Zone.Thread);
        }
        LTraceFileBytesLibrary::Put<uint32>(Bytes, static_cast<uint32>(Frame.Counters.Num()));
        for (const FTraceCounter& Counter : Frame.Counters)
        {
            LTraceFileBytesLibrary::Put<uint32>(Bytes, IndexOf(Counter.Name));
            LTraceFileBytesLibrary::Put<double>(Bytes, Counter.Value);
        }
        LTraceFileBytesLibrary::Put<uint32>(Bytes, static_cast<uint32>(Frame.Messages.Num()));
        for (const FTraceMessage& Message : Frame.Messages)
        {
            LTraceFileBytesLibrary::Put<uint8>(Bytes, static_cast<uint8>(Message.Level));
            LTraceFileBytesLibrary::PutText(Bytes, Message.Category);
            LTraceFileBytesLibrary::PutText(Bytes, Message.Text);
        }
    }
    return Bytes;
}

TResult<MTraceRecording> MTraceRecording::Read(TArrayView<const uint8> Bytes)
{
    int32 Offset = static_cast<int32>(sizeof(TraceFileMagic));
    if (Bytes.Num() < Offset || LMemoryLibrary::Compare(Bytes.GetData(), TraceFileMagic, sizeof(TraceFileMagic)) != 0)
    {
        return MakeError("This is not an .mtrace file.");
    }
    uint32 Format = 0;
    if (!LTraceFileBytesLibrary::Take(Bytes, Offset, Format) || Format < OldestTraceFileFormat || Format > TraceFileFormat)
    {
        return MakeError("The .mtrace file has format {}; this program reads format {}.", Format, TraceFileFormat);
    }

    // The names come first; the frames name them by their place
    MTraceRecording Recording;
    TArray<const char*> Kept;
    uint32 Count = 0;
    bool bWhole = LTraceFileBytesLibrary::Take(Bytes, Offset, Count);
    for (uint32 Index = 0; bWhole && Index < Count; ++Index)
    {
        FString Name;
        bWhole = LTraceFileBytesLibrary::TakeText(Bytes, Offset, Name);
        Kept.Add(Recording.Keep(Name));
    }
    bWhole = bWhole && LTraceFileBytesLibrary::Take(Bytes, Offset, Count);
    for (uint32 Index = 0; bWhole && Index < Count; ++Index)
    {
        FTraceFrame Frame;
        bWhole = LTraceFileBytesLibrary::TakeFrame(Bytes, Offset, Format, TArrayView<const char* const>(Kept.GetData(), Kept.Num()), Frame);
        Recording.Frames.Add(MoveTemp(Frame));
    }
    if (!bWhole)
    {
        return MakeError("The .mtrace file ends too early: it is cut short or damaged.");
    }
    return Recording;
}

TResult<MTraceRecording> MTraceRecording::Open(FStringView Path)
{
    const TResult<TArray<uint8>> Bytes = LFileSystemLibrary::ReadBinaryFile(Path);
    ENGINE_RETURN_IF_ERROR(Bytes);
    const TArray<uint8>& Data = Bytes.GetValue();
    TResult<MTraceRecording> Read = MTraceRecording::Read(TArrayView<const uint8>(Data.GetData(), Data.Num()));
    if (Read.IsError())
    {
        return MakeError("'{}': {}", Path, Read.GetError().Message);
    }
    return Read;
}

TResult<void> MTraceRecording::Save(FStringView Path) const
{
    const TArray<uint8> Bytes = Write();
    return LFileSystemLibrary::WriteBinaryFile(Path, TArrayView<const uint8>(Bytes.GetData(), Bytes.Num()));
}

FString MTraceRecording::WriteChromeTrace() const
{
    // Each zone a complete event in microseconds, each counter at its frame's start
    TArray<FString> Events;
    const uint64 Origin = Frames.IsEmpty() ? 0 : Frames[0].StartNanoseconds;
    const auto Microseconds = [](uint64 Nanoseconds)
    {
        return LJsonWriterLibrary::Number(static_cast<double>(Nanoseconds) / 1000.0);
    };
    const auto Name = [](const char* Text)
    {
        return LJsonWriterLibrary::String(Text != nullptr ? FStringView(Text) : FStringView());
    };
    for (const FTraceFrame& Frame : Frames)
    {
        const FString FrameStart = Microseconds(Frame.StartNanoseconds - LMathLibrary::Min(Frame.StartNanoseconds, Origin));
        const FJsonField FrameEvent[] = {
            {"name", LJsonWriterLibrary::String(FString::Format("Frame {}", Frame.Index))},
            {"cat", LJsonWriterLibrary::String("frame")},
            {"ph", LJsonWriterLibrary::String("X")},
            {"ts", FrameStart},
            {"dur", Microseconds(Frame.EndNanoseconds - Frame.StartNanoseconds)},
            {"pid", LJsonWriterLibrary::Integer(1)},
            {"tid", LJsonWriterLibrary::Integer(1000)},
        };
        Events.Add(LJsonWriterLibrary::Object(FrameEvent));
        for (const FTraceZone& Zone : Frame.Zones)
        {
            const FJsonField ZoneEvent[] = {
                {"name", Name(Zone.Name)},
                {"ph", LJsonWriterLibrary::String("X")},
                {"ts", Microseconds(Zone.StartNanoseconds - LMathLibrary::Min(Zone.StartNanoseconds, Origin))},
                {"dur", Microseconds(Zone.EndNanoseconds - Zone.StartNanoseconds)},
                {"pid", LJsonWriterLibrary::Integer(1)},
                {"tid", LJsonWriterLibrary::Integer(Zone.Thread)},
            };
            Events.Add(LJsonWriterLibrary::Object(ZoneEvent));
        }
        for (const FTraceCounter& Counter : Frame.Counters)
        {
            const FJsonField Value[] = {{"value", LJsonWriterLibrary::Number(Counter.Value)}};
            const FJsonField CounterEvent[] = {
                {"name", Name(Counter.Name)},
                {"ph", LJsonWriterLibrary::String("C")},
                {"ts", FrameStart},
                {"pid", LJsonWriterLibrary::Integer(1)},
                {"args", LJsonWriterLibrary::Object(Value)},
            };
            Events.Add(LJsonWriterLibrary::Object(CounterEvent));
        }
        for (const FTraceMessage& Message : Frame.Messages)
        {
            const FJsonField MessageEvent[] = {
                {"name", LJsonWriterLibrary::String(Message.Text)},
                {"cat", LJsonWriterLibrary::String(Message.Category)},
                {"ph", LJsonWriterLibrary::String("i")},
                {"s", LJsonWriterLibrary::String("g")},
                {"ts", FrameStart},
                {"pid", LJsonWriterLibrary::Integer(1)},
                {"tid", LJsonWriterLibrary::Integer(0)},
            };
            Events.Add(LJsonWriterLibrary::Object(MessageEvent));
        }
    }
    const FJsonField Document[] = {
        {"traceEvents", LJsonWriterLibrary::Array(Events)},
        {"displayTimeUnit", LJsonWriterLibrary::String("ms")},
    };
    return LJsonWriterLibrary::Object(Document);
}

TResult<void> MTraceRecording::ExportChromeTrace(FStringView Path) const
{
    return LFileSystemLibrary::WriteTextFile(Path, WriteChromeTrace());
}
