#include "Rendering/Libraries/LGoldenImagesLibrary.h"

#include <doctest/doctest.h>

// The smallest file of a test, with Rest after its scene
static TResult<FGoldenImage> ParseGolden(FStringView Rest)
{
    const FString Text = FString::Format("[Golden]\nScene = \"c89ad0fe-1164-46ad-a663-32513a1507be\"\n{}", Rest);
    return LGoldenImagesLibrary::Parse(Text, "Tests/Golden/Hills.toml");
}

TEST_CASE("Engine.Rendering.GoldenImages.Problems")
{
    const auto GetProblem = [](FStringView Rest)
    {
        const TResult<FGoldenImage> Golden = ParseGolden(Rest);
        REQUIRE(Golden.IsError());
        return Golden.GetError().Message;
    };
    CHECK(GetProblem("Frames = ?\n").StartsWith("Tests/Golden/Hills.toml:3: "));
    CHECK(GetProblem("Frame = 60\n").Contains("unknown key 'Frame'"));
    CHECK(GetProblem("Width = 8\n").Contains("Width and Height from 16 to 8192"));
    CHECK(GetProblem("Probes = [{ Pixel = [700, 20], Nits = 80 }]\n").Contains("inside the picture"));
    CHECK(GetProblem("Probes = [{ Pixel = [10, 20] }]\n").Contains("inside the picture"));

    // A number of the wrong kind is told, not taken as the default
    CHECK(GetProblem("Width = 320.0\n").Contains("whole numbers"));
    CHECK(GetProblem("Frames = \"60\"\n").Contains("whole numbers"));
    CHECK(LGoldenImagesLibrary::Parse("[Golden]\nFrames = 60\n", "Hills.toml").GetError().Message.Contains("needs Scene"));
    CHECK(LGoldenImagesLibrary::Parse("", "Hills.toml").GetError().Message.Contains("no [Golden] table"));
}
