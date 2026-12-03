#include "Profiling/MTraceRecording.h"

#include "FileSystem/Library/FFileSystem.h"
#include "Json/Library/FJsonWriter.h"
#include "Profiling/Library/FTrace.h"

#include <cstring>

// Writing and reading the numbers of an .mtrace file, in the machine's byte order
class FTraceFileBytes final
{
public: // Functions
    FTraceFileBytes() = delete;

    /** Adds Value's bytes to Bytes */
    template <typename ValueType>
    static void Put(TArray<uint8>& Bytes, ValueType Value)
    {
        uint8 Raw[sizeof(ValueType)];
        std::memcpy(Raw, &Value, sizeof(ValueType));
        for (const uint8 Byte : Raw)
        {
            Bytes.Add(Byte);
        }
    }

    /** Reads a value at Offset and moves past it; false when the bytes end first */
    template <typename ValueType>
    [[nodiscard]] static bool Take(TArrayView<const uint8> Bytes, int32& Offset, ValueType& Value)
    {
        if (Offset < 0 || Offset + static_cast<int32>(sizeof(ValueType)) > Bytes.Num())
        {
            return false;
        }
        std::memcpy(&Value, Bytes.GetData() + Offset, sizeof(ValueType));
        Offset += static_cast<int32>(sizeof(ValueType));
        return true;
    }

    /** Adds Text's length, then its bytes, to Bytes */
    static void PutText(TArray<uint8>& Bytes, FStringView Text)
    {
        Put<uint32>(Bytes, static_cast<uint32>(Text.Len()));
        for (int32 Index = 0; Index < Text.Len(); ++Index)
        {
            Bytes.Add(static_cast<uint8>(Text[Index]));
        }
    }

    /** Reads text that PutText wrote at Offset and moves past it; false when the bytes end first */
    [[nodiscard]] static bool TakeText(TArrayView<const uint8> Bytes, int32& Offset, FString& Text)
    {
        uint32 Length = 0;
        if (!Take(Bytes, Offset, Length) || Offset + static_cast<int32>(Length) > Bytes.Num())
        {
            return false;
        }
        Text = FString(FStringView(reinterpret_cast<const char*>(Bytes.GetData() + Offset), static_cast<int32>(Length)));
        Offset += static_cast<int32>(Length);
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
    FTrace::ReadFrames([&Recording](TArrayView<const FTraceFrame> Frames)
    {
        Recording = FromFrames(Frames);
    });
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
    const FString Key(Name);
    if (const int32* const Found = NameIndices.Find(Key))
    {
        return Names[*Found]->GetCStr();
    }
    NameIndices.Add(Key, Names.Num());
    Names.Add(MakeUnique<FString>(Key));
    return Names.Last()->GetCStr();
}

TArray<uint8> MTraceRecording::Write() const
{
    // The magic and format, the names, then each frame with its zones and counters, names as indices
    TArray<uint8> Bytes;
    for (const char Character : TraceFileMagic)
    {
        Bytes.Add(static_cast<uint8>(Character));
    }
    FTraceFileBytes::Put<uint32>(Bytes, TraceFileFormat);
    FTraceFileBytes::Put<uint32>(Bytes, static_cast<uint32>(Names.Num()));
    for (const TUniquePtr<FString>& Name : Names)
    {
        FTraceFileBytes::Put<uint32>(Bytes, static_cast<uint32>(Name->Len()));
        for (int32 Index = 0; Index < Name->Len(); ++Index)
        {
            Bytes.Add(static_cast<uint8>((*Name)[Index]));
        }
    }
    const auto IndexOf = [this](const char* Name)
    {
        const int32* const Found = NameIndices.Find(FString(Name != nullptr ? FStringView(Name) : FStringView()));
        return Found != nullptr ? static_cast<uint32>(*Found) : 0u;
    };
    FTraceFileBytes::Put<uint32>(Bytes, static_cast<uint32>(Frames.Num()));
    for (const FTraceFrame& Frame : Frames)
    {
        FTraceFileBytes::Put<uint64>(Bytes, Frame.Index);
        FTraceFileBytes::Put<uint64>(Bytes, Frame.StartNanoseconds);
        FTraceFileBytes::Put<uint64>(Bytes, Frame.EndNanoseconds);
        FTraceFileBytes::Put<uint32>(Bytes, static_cast<uint32>(Frame.Zones.Num()));
        for (const FTraceZone& Zone : Frame.Zones)
        {
            FTraceFileBytes::Put<uint32>(Bytes, IndexOf(Zone.Name));
            FTraceFileBytes::Put<uint64>(Bytes, Zone.StartNanoseconds);
            FTraceFileBytes::Put<uint64>(Bytes, Zone.EndNanoseconds);
            FTraceFileBytes::Put<int32>(Bytes, Zone.Depth);
            FTraceFileBytes::Put<int32>(Bytes, Zone.Thread);
        }
        FTraceFileBytes::Put<uint32>(Bytes, static_cast<uint32>(Frame.Counters.Num()));
        for (const FTraceCounter& Counter : Frame.Counters)
        {
            FTraceFileBytes::Put<uint32>(Bytes, IndexOf(Counter.Name));
            FTraceFileBytes::Put<double>(Bytes, Counter.Value);
        }
        FTraceFileBytes::Put<uint32>(Bytes, static_cast<uint32>(Frame.Messages.Num()));
        for (const FTraceMessage& Message : Frame.Messages)
        {
            FTraceFileBytes::Put<uint8>(Bytes, static_cast<uint8>(Message.Level));
            FTraceFileBytes::PutText(Bytes, Message.Category);
            FTraceFileBytes::PutText(Bytes, Message.Text);
        }
    }
    return Bytes;
}

TResult<MTraceRecording> MTraceRecording::Read(TArrayView<const uint8> Bytes)
{
    if (Bytes.Num() < 8 || std::memcmp(Bytes.GetData(), TraceFileMagic, 8) != 0)
    {
        return MakeError("This is not an .mtrace file.");
    }
    int32 Offset = 8;
    uint32 Format = 0;
    uint32 NameCount = 0;
    if (!FTraceFileBytes::Take(Bytes, Offset, Format) || Format < OldestTraceFileFormat || Format > TraceFileFormat)
    {
        return MakeError("The .mtrace file has format {}; this program reads format {}.", Format, TraceFileFormat);
    }
    const auto Broken = []()
    {
        return MakeError("The .mtrace file ends too early: it is cut short or damaged.");
    };
    if (!FTraceFileBytes::Take(Bytes, Offset, NameCount))
    {
        return Broken();
    }

    // The names come first; the frames name them by their place
    MTraceRecording Recording;
    TArray<const char*> Kept;
    for (uint32 Index = 0; Index < NameCount; ++Index)
    {
        uint32 Length = 0;
        if (!FTraceFileBytes::Take(Bytes, Offset, Length) || Offset + static_cast<int32>(Length) > Bytes.Num())
        {
            return Broken();
        }
        Kept.Add(Recording.Keep(FStringView(reinterpret_cast<const char*>(Bytes.GetData() + Offset), static_cast<int32>(Length))));
        Offset += static_cast<int32>(Length);
    }
    const auto NameAt = [&Kept](uint32 Index) -> const char*
    {
        return Index < static_cast<uint32>(Kept.Num()) ? Kept[static_cast<int32>(Index)] : "";
    };
    uint32 FrameCount = 0;
    if (!FTraceFileBytes::Take(Bytes, Offset, FrameCount))
    {
        return Broken();
    }
    for (uint32 FrameIndex = 0; FrameIndex < FrameCount; ++FrameIndex)
    {
        FTraceFrame Frame;
        uint32 ZoneCount = 0;
        if (!FTraceFileBytes::Take(Bytes, Offset, Frame.Index) || !FTraceFileBytes::Take(Bytes, Offset, Frame.StartNanoseconds) || !FTraceFileBytes::Take(Bytes, Offset, Frame.EndNanoseconds) || !FTraceFileBytes::Take(Bytes, Offset, ZoneCount))
        {
            return Broken();
        }
        for (uint32 ZoneIndex = 0; ZoneIndex < ZoneCount; ++ZoneIndex)
        {
            FTraceZone Zone;
            uint32 Name = 0;
            if (!FTraceFileBytes::Take(Bytes, Offset, Name) || !FTraceFileBytes::Take(Bytes, Offset, Zone.StartNanoseconds) || !FTraceFileBytes::Take(Bytes, Offset, Zone.EndNanoseconds) || !FTraceFileBytes::Take(Bytes, Offset, Zone.Depth) || !FTraceFileBytes::Take(Bytes, Offset, Zone.Thread))
            {
                return Broken();
            }
            Zone.Name = NameAt(Name);
            Frame.Zones.Add(Zone);
        }
        uint32 CounterCount = 0;
        if (!FTraceFileBytes::Take(Bytes, Offset, CounterCount))
        {
            return Broken();
        }
        for (uint32 CounterIndex = 0; CounterIndex < CounterCount; ++CounterIndex)
        {
            FTraceCounter Counter;
            uint32 Name = 0;
            if (!FTraceFileBytes::Take(Bytes, Offset, Name) || !FTraceFileBytes::Take(Bytes, Offset, Counter.Value))
            {
                return Broken();
            }
            Counter.Name = NameAt(Name);
            Frame.Counters.Add(Counter);
        }
        uint32 MessageCount = 0;
        if (Format >= 2 && !FTraceFileBytes::Take(Bytes, Offset, MessageCount))
        {
            return Broken();
        }
        for (uint32 MessageIndex = 0; MessageIndex < MessageCount; ++MessageIndex)
        {
            FTraceMessage Message;
            uint8 Level = 0;
            if (!FTraceFileBytes::Take(Bytes, Offset, Level) || Level > static_cast<uint8>(ELogLevel::Error) || !FTraceFileBytes::TakeText(Bytes, Offset, Message.Category) || !FTraceFileBytes::TakeText(Bytes, Offset, Message.Text))
            {
                return Broken();
            }
            Message.Level = static_cast<ELogLevel>(Level);
            Frame.Messages.Add(MoveTemp(Message));
        }
        Recording.Frames.Add(MoveTemp(Frame));
    }
    return Recording;
}

TResult<MTraceRecording> MTraceRecording::Open(FStringView Path)
{
    const TResult<TArray<uint8>> Bytes = FFileSystem::ReadBinaryFile(Path);
    if (Bytes.IsError())
    {
        return Bytes.GetError();
    }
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
    return FFileSystem::WriteBinaryFile(Path, TArrayView<const uint8>(Bytes.GetData(), Bytes.Num()));
}

FString MTraceRecording::WriteChromeTrace() const
{
    // Each zone a complete event in microseconds, and each counter a counter event at its frame's start
    const auto Object = [](const TArray<FJsonField>& Fields)
    {
        return FJsonWriter::Object(Fields);
    };
    TArray<FString> Events;
    const uint64 Origin = Frames.IsEmpty() ? 0 : Frames[0].StartNanoseconds;
    const auto Microseconds = [Origin](uint64 Nanoseconds)
    {
        return FJsonWriter::Number(static_cast<double>(Nanoseconds - FMath::Min(Nanoseconds, Origin)) / 1000.0);
    };
    for (const FTraceFrame& Frame : Frames)
    {
        Events.Add(Object({{"name", FJsonWriter::String(FString::Format("Frame {}", Frame.Index))}, {"cat", FJsonWriter::String("frame")}, {"ph", FJsonWriter::String("X")}, {"ts", Microseconds(Frame.StartNanoseconds)}, {"dur", FJsonWriter::Number(static_cast<double>(Frame.EndNanoseconds - Frame.StartNanoseconds) / 1000.0)}, {"pid", FJsonWriter::Integer(1)}, {"tid", FJsonWriter::Integer(1000)}}));
        for (const FTraceZone& Zone : Frame.Zones)
        {
            Events.Add(Object({{"name", FJsonWriter::String(Zone.Name != nullptr ? FStringView(Zone.Name) : FStringView())}, {"ph", FJsonWriter::String("X")}, {"ts", Microseconds(Zone.StartNanoseconds)}, {"dur", FJsonWriter::Number(static_cast<double>(Zone.EndNanoseconds - Zone.StartNanoseconds) / 1000.0)}, {"pid", FJsonWriter::Integer(1)}, {"tid", FJsonWriter::Integer(Zone.Thread)}}));
        }
        for (const FTraceCounter& Counter : Frame.Counters)
        {
            Events.Add(Object({{"name", FJsonWriter::String(Counter.Name != nullptr ? FStringView(Counter.Name) : FStringView())}, {"ph", FJsonWriter::String("C")}, {"ts", Microseconds(Frame.StartNanoseconds)}, {"pid", FJsonWriter::Integer(1)}, {"args", Object({{"value", FJsonWriter::Number(Counter.Value)}})}}));
        }
        for (const FTraceMessage& Message : Frame.Messages)
        {
            Events.Add(Object({{"name", FJsonWriter::String(Message.Text)}, {"cat", FJsonWriter::String(Message.Category)}, {"ph", FJsonWriter::String("i")}, {"s", FJsonWriter::String("g")}, {"ts", Microseconds(Frame.StartNanoseconds)}, {"pid", FJsonWriter::Integer(1)}, {"tid", FJsonWriter::Integer(0)}}));
        }
    }
    return Object({{"traceEvents", FJsonWriter::Array(Events)}, {"displayTimeUnit", FJsonWriter::String("ms")}});
}

TResult<void> MTraceRecording::ExportChromeTrace(FStringView Path) const
{
    return FFileSystem::WriteTextFile(Path, WriteChromeTrace());
}
