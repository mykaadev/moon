#include "Assets/Images/Libraries/LSpriteSheetsLibrary.h"
#include "Assets/Libraries/LAssetFileLibrary.h"
#include "AssetsTestHelpers.h"
#include "Core/FileSystem/Libraries/LPathLibrary.h"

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

TEST_CASE("A grid cuts the whole cells of a picture and leaves out the empty ones")
{
    const FImage Image = MakeDrawing({"XX  X", "XX  X", "  XXX", "  XXX"});
    FSpriteGrid Grid;
    Grid.CellSize = FVector2(2.0f, 2.0f);
    const TArray<FSpritePiece> Drawn = LSpriteSheetsLibrary::CutGrid(Image, Grid);
    REQUIRE(Drawn.Num() == 2);
    CHECK(Drawn[1].Position == FVector2(2.0f, 2.0f));
    Grid.bSkipEmpty = false;
    CHECK(LSpriteSheetsLibrary::CutGrid(Image, Grid).Num() == 4);
    Grid.Offset = FVector2(1.0f, 0.0f);
    Grid.Spacing = FVector2(1.0f, 0.0f);
    const TArray<FSpritePiece> Apart = LSpriteSheetsLibrary::CutGrid(Image, Grid);
    REQUIRE(Apart.Num() == 2);
    CHECK(Apart[0].Position == FVector2(1.0f, 0.0f));
}

TEST_CASE("Shapes get a box each, in reading order, and boxes that overlap join")
{
    const TArray<FSpritePiece> Two = LSpriteSheetsLibrary::CutShapes(MakeDrawing({"    X", "XX  X", "XX  X"}));
    REQUIRE(Two.Num() == 2);
    CHECK(Two[0].Position == FVector2(0.0f, 1.0f));
    CHECK(Two[0].Size == FVector2(2.0f, 2.0f));
    CHECK(Two[1].Size == FVector2(1.0f, 3.0f));

    // A dot inside a ring belongs to the ring
    CHECK(LSpriteSheetsLibrary::CutShapes(MakeDrawing({"XXXXX", "X   X", "X X X", "X   X", "XXXXX"})).Num() == 1);
    CHECK(LSpriteSheetsLibrary::CutShapes(MakeDrawing({"   ", "   "})).IsEmpty());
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

TEST_CASE("A texture's head keeps its pieces and the size of a pixel")
{
    const MTemporaryDirectory Temporary;
    const FString MetaPath = LPathLibrary::Combine(Temporary.GetPath(), "Hero.asset");
    FAssetMeta Meta;
    Meta.Id = FAssetId::New();
    Meta.Type = "Texture";
    Meta.Sprites.PixelSize = 4.0f;
    FSpritePiece& Piece = Meta.Sprites.Pieces.Emplace();
    Piece.Name = "Jump";
    Piece.Position = FVector2(16.0f, 32.0f);
    Piece.Size = FVector2(16.0f, 24.0f);
    REQUIRE(LAssetFileLibrary::Save(MetaPath, Meta, "image").IsOk());
    const TResult<FAssetMeta> Read = LAssetFileLibrary::LoadMeta(MetaPath);
    REQUIRE(Read.IsOk());
    CHECK(Read->Sprites.PixelSize == 4.0f);
    REQUIRE(Read->Sprites.Pieces.Num() == 1);
    CHECK(Read->Sprites.Pieces[0].Name == "Jump");
    CHECK(Read->Sprites.Pieces[0].Size == FVector2(16.0f, 24.0f));
}
