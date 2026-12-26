#include "AnimationEditor/Sheets/Libraries/LSheetRowsLibrary.h"

#include <doctest/doctest.h>

// A sheet with Rows rows of Columns pieces, 10 pixels large, named Name_0 and on
static FSpriteSheet MakeSheet(FStringView Name, int32 Rows, int32 Columns)
{
    FSpriteSheet Sheet;
    for (int32 Index = 0; Index < Rows * Columns; ++Index)
    {
        FSpritePiece& Piece = Sheet.Pieces.Emplace();
        Piece.Name = FString::Format("{}_{}", Name, Index);
        Piece.Position = FVector2(static_cast<float>(Index % Columns) * 10.0f, static_cast<float>(Index / Columns) * 10.0f);
        Piece.Size = FVector2(10.0f, 10.0f);
    }
    return Sheet;
}

// Gives each row a flipbook, as if it was made
static void MakeFlipbooks(TArray<FSheetRow>& Rows)
{
    for (FSheetRow& Row : Rows)
    {
        Row.Flipbook = FAssetId(FGuid::NewGuid());
    }
}

TEST_CASE("SheetRows: three rows and their mirrored side are four directions")
{
    TArray<FSheetRow> Rows = LSheetRowsLibrary::Find(MakeSheet("Hero", 3, 2));
    Rows[0].Sequence = "Walk";
    LSheetRowsLibrary::SetOrder(Rows, ESheetOrder::RightUpDown);
    CHECK(Rows[2].Sequence == "Walk");
    MakeFlipbooks(Rows);
    FAnimationSet Set;
    REQUIRE(LSheetRowsLibrary::AddTo(Set, Rows, "", true).IsOk());
    REQUIRE(Set.Sequences.Num() == 1);
    CHECK(Set.Sequences[0].Directions == 4);
    REQUIRE(Set.Sequences[0].Pictures.Num() == 4);
    const FSequencePicture& Left = Set.Sequences[0].Pictures[3];
    CHECK(Left.Direction == 2);
    CHECK(Left.bMirror);
    CHECK(Left.Flipbook == Rows[0].Flipbook);
}
