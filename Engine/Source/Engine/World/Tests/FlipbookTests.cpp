#include "World/Flipbooks/Libraries/LFlipbooksLibrary.h"
#include "World/Objects/MWorld.h"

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
        Steps += Flipbook.Frames[LFlipbooksLibrary::GetFrameAtStep(Flipbook, Step)].Piece;
    }
    return Steps;
}

TEST_CASE("A flipbook shows each frame for its length, then starts again or stays")
{
    FFlipbook Flipbook = MakeTestFlipbook();
    CHECK(ReadSteps(Flipbook, 6) == "ABBCAB");
    CHECK(LFlipbooksLibrary::GetFrameAt(Flipbook, 0.0f) == 0);
    CHECK(LFlipbooksLibrary::GetFrameAt(Flipbook, 0.25f) == 1);
    CHECK(LFlipbooksLibrary::GetFrameAt(Flipbook, 0.45f) == 0);
    Flipbook.bLoop = false;
    CHECK(ReadSteps(Flipbook, 6) == "ABBCCC");
    CHECK(LFlipbooksLibrary::GetFrameAt(FFlipbook(), 1.0f) == IndexNone);
}

TEST_CASE("A frame fires its event once each time that it starts")
{
    FFlipbook Flipbook = MakeTestFlipbook();
    Flipbook.Frames[1].Event = "Footstep";
    CHECK(LFlipbooksLibrary::GetEventAtStep(Flipbook, 0).IsEmpty());
    CHECK(LFlipbooksLibrary::GetEventAtStep(Flipbook, 1) == "Footstep");
    CHECK(LFlipbooksLibrary::GetEventAtStep(Flipbook, 2).IsEmpty());
    CHECK(LFlipbooksLibrary::GetEventAtStep(Flipbook, 5) == "Footstep");
    Flipbook.bLoop = false;
    CHECK(LFlipbooksLibrary::GetEventAtStep(Flipbook, 5).IsEmpty());
}

