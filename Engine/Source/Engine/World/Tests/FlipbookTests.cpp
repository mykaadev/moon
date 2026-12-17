#include "Flipbooks/Library/FFlipbooks.h"

#include <doctest/doctest.h>

/** A flipbook of the pieces A, B and C at 10 frames per second, B twice as long */
static FFlipbook MakeTestFlipbook()
{
    FFlipbook Flipbook;
    Flipbook.FramesPerSecond = 10.0f;
    for (const char* const Name : {"A", "B", "C"})
    {
        Flipbook.Frames.Emplace().Piece = Name;
    }
    Flipbook.Frames[1].Length = 2;
    return Flipbook;
}

/** The pieces that show at the first Count steps, as one word */
static FString ReadSteps(const FFlipbook& Flipbook, int32 Count)
{
    FString Steps;
    for (int32 Step = 0; Step < Count; ++Step)
    {
        Steps += Flipbook.Frames[FFlipbooks::GetFrameAtStep(Flipbook, Step)].Piece;
    }
    return Steps;
}

TEST_CASE("A flipbook shows each frame for its length, then starts again or stays")
{
    FFlipbook Flipbook = MakeTestFlipbook();
    CHECK(ReadSteps(Flipbook, 6) == "ABBCAB");
    CHECK(FFlipbooks::GetFrameAt(Flipbook, 0.0f) == 0);
    CHECK(FFlipbooks::GetFrameAt(Flipbook, 0.25f) == 1);
    CHECK(FFlipbooks::GetFrameAt(Flipbook, 0.45f) == 0);
    Flipbook.bLoop = false;
    CHECK(ReadSteps(Flipbook, 6) == "ABBCCC");
    CHECK(FFlipbooks::GetFrameAt(FFlipbook(), 1.0f) == IndexNone);
}

TEST_CASE("A flipbook plays in reverse, and forward then back")
{
    FFlipbook Flipbook = MakeTestFlipbook();
    Flipbook.Play = EFlipbookPlay::Reverse;
    CHECK(ReadSteps(Flipbook, 5) == "CBBAC");
    Flipbook.Play = EFlipbookPlay::PingPong;
    CHECK(ReadSteps(Flipbook, 8) == "ABBCBBAB");
    Flipbook.Frames.SetNum(1);
    CHECK(ReadSteps(Flipbook, 3) == "AAA");
}

TEST_CASE("A frame fires its event once each time that it starts")
{
    FFlipbook Flipbook = MakeTestFlipbook();
    Flipbook.Frames[1].Event = "Footstep";
    CHECK(FFlipbooks::GetEventAtStep(Flipbook, 0).IsEmpty());
    CHECK(FFlipbooks::GetEventAtStep(Flipbook, 1) == "Footstep");
    CHECK(FFlipbooks::GetEventAtStep(Flipbook, 2).IsEmpty());
    CHECK(FFlipbooks::GetEventAtStep(Flipbook, 5) == "Footstep");
    Flipbook.bLoop = false;
    CHECK(FFlipbooks::GetEventAtStep(Flipbook, 5).IsEmpty());
}

TEST_CASE("A flipbook reads back as it was written, and a bad one names its file")
{
    FFlipbook Flipbook = MakeTestFlipbook();
    Flipbook.Frames[2].Event = "Land";
    Flipbook.Play = EFlipbookPlay::PingPong;
    Flipbook.bLoop = false;
    const TResult<FFlipbook> Read = FFlipbooks::Parse(FFlipbooks::Write(Flipbook, "# A flame\n"), "Flame.flipbook");
    REQUIRE(Read.IsOk());
    CHECK(Read->FramesPerSecond == 10.0f);
    CHECK(Read->Play == EFlipbookPlay::PingPong);
    CHECK_FALSE(Read->bLoop);
    REQUIRE(Read->Frames.Num() == 3);
    CHECK(Read->Frames[1].Piece == "B");
    CHECK(Read->Frames[1].Length == 2);
    CHECK(Read->Frames[2].Event == "Land");
    CHECK(FFlipbooks::Parse("[Flipbook]\nFramesPerSecond = \"four\"\n", "Bad.flipbook").GetError().Message.Contains("Bad.flipbook"));
}
