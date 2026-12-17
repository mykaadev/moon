#include "Flipbooks/Library/FFlipbooks.h"

#include <doctest/doctest.h>

TEST_CASE("A flipbook shows its frames in turn at its rate, from its place on the sheet")
{
    FFlipbook Flipbook;
    Flipbook.FrameSize = FVector2(32.0f, 16.0f);
    Flipbook.Columns = 3;
    Flipbook.FirstFrame = 2;
    Flipbook.FrameCount = 4;
    Flipbook.FramesPerSecond = 10.0f;
    CHECK(FFlipbooks::GetFrameAt(Flipbook, 0.0f) == 0);
    CHECK(FFlipbooks::GetFrameAt(Flipbook, 0.25f) == 2);
    CHECK(FFlipbooks::GetFrameAt(Flipbook, 0.45f) == 0);
    Flipbook.bLoop = false;
    CHECK(FFlipbooks::GetFrameAt(Flipbook, 5.0f) == 3);

    // The sheet's frames 2, 3, 4 and 5 in rows of three
    CHECK(FFlipbooks::GetFramePosition(Flipbook, 0).X == 64.0f);
    CHECK(FFlipbooks::GetFramePosition(Flipbook, 1).X == 0.0f);
    CHECK(FFlipbooks::GetFramePosition(Flipbook, 1).Y == 16.0f);
    CHECK(FFlipbooks::GetFramePosition(Flipbook, 3).X == 64.0f);

    const TResult<FFlipbook> Parsed = FFlipbooks::Parse("[Flipbook]\nColumns = 4\nFrameCount = 4\nFramesPerSecond = 18.0\nbLoop = false\n", "Flame.flipbook");
    REQUIRE(Parsed.IsOk());
    CHECK(Parsed->Columns == 4);
    CHECK(Parsed->FramesPerSecond == 18.0f);
    CHECK_FALSE(Parsed->bLoop);
    CHECK(FFlipbooks::Parse("[Flipbook]\nColumns = \"four\"\n", "Bad.flipbook").GetError().Message.Contains("Bad.flipbook"));
}
