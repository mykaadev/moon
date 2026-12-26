#include "Core/Profiling/Objects/MTraceRecording.h"

#include <doctest/doctest.h>

// Helpers for the tests in this file
class LTraceRecordingTestLibrary final
{
public: // Functions
    LTraceRecordingTestLibrary() = delete;

    /** A frame with a zone inside another and a counter, as the trace records them */
    [[nodiscard]] static FTraceFrame MakeFrame(uint64 Index, uint64 Start)
    {
        FTraceFrame Frame;
        Frame.Index = Index;
        Frame.StartNanoseconds = Start;
        Frame.EndNanoseconds = Start + 16'000'000;
        FTraceZone Physics;
        Physics.Name = "Physics.Step";
        Physics.StartNanoseconds = Start + 2'000'000;
        Physics.EndNanoseconds = Start + 5'000'000;
        Physics.Depth = 1;
        Physics.Thread = 2;
        Frame.Zones.Add(Physics);
        FTraceZone Update;
        Update.Name = "Update";
        Update.StartNanoseconds = Start + 1'000'000;
        Update.EndNanoseconds = Start + 9'000'000;
        Update.Depth = 0;
        Update.Thread = 0;
        Frame.Zones.Add(Update);
        FTraceCounter Sprites;
        Sprites.Name = "Sprites";
        Sprites.Value = 182.0;
        Frame.Counters.Add(Sprites);
        FTraceMessage Message;
        Message.Category = "Assets";
        Message.Level = ELogLevel::Warning;
        Message.Text = "Slow load";
        Frame.Messages.Add(Message);
        return Frame;
    }
};

TEST_CASE("A trace recording keeps its frames through an .mtrace file, with names of its own")
{
    const FTraceFrame Frames[] = {LTraceRecordingTestLibrary::MakeFrame(7, 1'000'000'000), LTraceRecordingTestLibrary::MakeFrame(8, 1'016'000'000)};
    const MTraceRecording Recording = MTraceRecording::FromFrames(Frames);
    const TArray<uint8> Bytes = Recording.Write();
    const TResult<MTraceRecording> Read = MTraceRecording::Read(TArrayView<const uint8>(Bytes.GetData(), Bytes.Num()));
    REQUIRE(Read.IsOk());
    const TArrayView<const FTraceFrame> Back = Read->GetFrames();
    REQUIRE(Back.Num() == 2);
    CHECK(Back[1].Index == 8);
    CHECK(Back[1].EndNanoseconds == 1'032'000'000);
    REQUIRE(Back[0].Zones.Num() == 2);
    CHECK(FStringView(Back[0].Zones[0].Name) == "Physics.Step");
    CHECK(Back[0].Zones[0].Thread == 2);
    CHECK(Back[0].Zones[0].Name != Frames[0].Zones[0].Name);
    CHECK(FStringView(Back[1].Counters[0].Name) == "Sprites");
    CHECK(Back[1].Counters[0].Value == 182.0);
    REQUIRE(Back[1].Messages.Num() == 1);
    CHECK(Back[1].Messages[0].Category == "Assets");
    CHECK(Back[1].Messages[0].Level == ELogLevel::Warning);
    CHECK(Back[1].Messages[0].Text == "Slow load");

    // Damaged or foreign bytes fail with a reason
    TArray<uint8> Cut = Recording.Write();
    Cut.SetNum(Cut.Num() - 5);
    CHECK(MTraceRecording::Read(TArrayView<const uint8>(Cut.GetData(), Cut.Num())).GetError().Message.Contains("cut short"));
    TArray<uint8> Damaged = Recording.Write();
    for (int32 Index = 16; Index < 20; ++Index)
    {
        Damaged[Index] = 0xFF;
    }
    CHECK(MTraceRecording::Read(TArrayView<const uint8>(Damaged.GetData(), Damaged.Num())).GetError().Message.Contains("cut short"));
    const uint8 Foreign[] = {'P', 'N', 'G', 0, 0, 0, 0, 0, 1};
    CHECK(MTraceRecording::Read(Foreign).IsError());
}

TEST_CASE("A trace recording exports Chrome trace events: the frames and zones in microseconds, and the counters")
{
    const FTraceFrame Frames[] = {LTraceRecordingTestLibrary::MakeFrame(7, 1'000'000'000)};
    const FString Json = MTraceRecording::FromFrames(Frames).WriteChromeTrace();
    CHECK(Json.StartsWith("{\"traceEvents\":["));
    CHECK(Json.Contains("\"name\":\"Physics.Step\",\"ph\":\"X\",\"ts\":2000,\"dur\":3000"));
    CHECK(Json.Contains("\"name\":\"Sprites\",\"ph\":\"C\""));
    CHECK(Json.Contains("\"name\":\"Frame 7\""));
    CHECK(Json.Contains("\"name\":\"Slow load\",\"cat\":\"Assets\",\"ph\":\"i\""));
}
