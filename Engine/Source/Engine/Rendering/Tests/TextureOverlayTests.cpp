#include "Rendering/UI/STextureOverlay.h"

#include <doctest/doctest.h>

TEST_CASE("The textures view totals each format and lists the largest textures")
{
    const FResidentTexture Textures[] = {
        {.Name = "Rock",
            .Format = EImageFormat::Bc7,
            .bSrgb = true,
            .Width = 1024,
            .Height = 1024,
            .MipCount = 11,
            .Bytes = 1398128},
        {.Name = "Content/Some/Very/Long/Folder/Name/Metal.png",
            .Format = EImageFormat::Rgba8,
            .Width = 64,
            .Height = 64,
            .MipCount = 7,
            .Bytes = 21844},
    };
    const TArray<FString> Lines = STextureOverlay::GetLines(Textures);
    REQUIRE(Lines.Num() == 5);
    CHECK(Lines[0] == "Textures  2 resident  1.35 MB");
    CHECK(Lines[1] == "  BC7      1    1.33 MB");
    CHECK(Lines[2] == "  RGBA8    1    0.02 MB");
    CHECK(Lines[3].StartsWith("Rock "));
    CHECK(Lines[3].Contains("BC7 sRGB"));
    CHECK(Lines[3].Contains("1024x1024"));
    CHECK(Lines[3].Contains("11 mips"));

    // A long name keeps its end
    CHECK(Lines[4].StartsWith("...ry/Long/Folder/Name/Metal.png "));
    CHECK(Lines[4].Contains("RGBA8 linear"));
}

TEST_CASE("The textures view lists the rest in one line")
{
    TArray<FResidentTexture> Textures;
    for (int32 Index = 0; Index < STextureOverlay::MaxRows + 3; ++Index)
    {
        Textures.Add({.Name = FString::Format("Texture{}", Index), .Width = 4, .Height = 4, .Bytes = 64});
    }
    const TArray<FString> Lines = STextureOverlay::GetLines(Textures);
    CHECK(Lines.Num() == 2 + STextureOverlay::MaxRows + 1);
    CHECK(Lines.Last() == "... and 3 more");
}
