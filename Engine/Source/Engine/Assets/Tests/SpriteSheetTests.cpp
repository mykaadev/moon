#include "Assets/Images/Libraries/LSpriteSheetsLibrary.h"
#include "AssetsTestHelpers.h"

#include <doctest/doctest.h>

/** A picture of Rows, one character for each pixel, where a space is empty */
static FImage MakeDrawing(std::initializer_list<FStringView> Rows)
{
    FImage Image;
    Image.Height = static_cast<int32>(Rows.size());
    Image.Width = Rows.begin()->Len();
    for (const FStringView Row : Rows)
    {
        for (int32 Index = 0; Index < Row.Len(); ++Index)
        {
            for (int32 Channel = 0; Channel < 4; ++Channel)
            {
                Image.Pixels.Add(Row[Index] == ' ' ? 0 : 255);
            }
        }
    }
    return Image;
}

TEST_CASE("A picture that is cut again keeps the names and pivots of its pieces")
{
    const FImage Image = MakeDrawing({"XX  XX", "XX  XX"});
    TArray<FSpritePiece> Old = LSpriteSheetsLibrary::CutShapes(Image);
    LSpriteSheetsLibrary::KeepNames(Old, {}, "Hero");
    REQUIRE(Old.Num() == 2);
    CHECK(Old[1].Name == "Hero_1");
    Old[1].Name = "Jump";
    Old[1].Pivot = FVector2(0.5f, 1.0f);

    FSpriteGrid Grid;
    Grid.CellSize = FVector2(2.0f, 2.0f);
    Grid.bSkipEmpty = false;
    TArray<FSpritePiece> Again = LSpriteSheetsLibrary::CutGrid(Image, Grid);
    LSpriteSheetsLibrary::KeepNames(Again, Old, "Hero");
    REQUIRE(Again.Num() == 3);
    CHECK(Again[0].Name == "Hero_0");
    CHECK(Again[1].Name == "Hero_1");
    CHECK(Again[2].Name == "Jump");
    CHECK(Again[2].Pivot.Y == 1.0f);
    CHECK(LSpriteSheetsLibrary::MakeName(Again, "Jump") == "Jump_2");
    CHECK(LSpriteSheetsLibrary::MakeName(Again, "Jump", 2) == "Jump");
}
