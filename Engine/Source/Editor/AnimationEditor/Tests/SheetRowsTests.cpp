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

TEST_CASE("SheetRows: pieces that lie beside each other are a row, also when they are not equally high")
{
    FSpriteSheet Sheet = MakeSheet("Hero", 2, 3);
    Sheet.Pieces[1].Position.Y = 2.0f;
    Sheet.Pieces[1].Size.Y = 8.0f;
    TArray<FSheetRow> Rows = LSheetRowsLibrary::Find(Sheet);
    REQUIRE(Rows.Num() == 2);
    REQUIRE(Rows[0].Pieces.Num() == 3);
    CHECK(Rows[0].Pieces[1] == "Hero_1");
    CHECK(Rows[1].Pieces[0] == "Hero_3");

    // The number alone says nothing, so they are counted
    CHECK(Rows[0].Sequence == "Animation 1");
    CHECK(Rows[1].Sequence == "Animation 2");
}

TEST_CASE("SheetRows: pieces with names of their own name their row and say where it looks")
{
    FSpriteSheet Sheet = MakeSheet("Hero", 4, 1);
    static constexpr FStringView Names[] = {"Hero_Walk_Side_0", "Hero_Walk_Front_0", "Hero_Walk_Back_0", "Hero_Heavy_Hit_0"};
    for (int32 Index = 0; Index < 4; ++Index)
    {
        Sheet.Pieces[Index].Name = FString(Names[Index]);
    }
    TArray<FSheetRow> Rows = LSheetRowsLibrary::Find(Sheet);
    REQUIRE(Rows.Num() == 4);
    CHECK(Rows[1].Sequence == "Walk");
    CHECK(Rows[1].Direction == ESheetDirection::Down);
    CHECK(Rows[2].Direction == ESheetDirection::Up);
    CHECK(Rows[3].Sequence == "Heavy_Hit");
    CHECK(Rows[3].Direction == ESheetDirection::Any);
    CHECK(LSheetRowsLibrary::FindOrder(Rows) == ESheetOrder::OneRow);
    Rows.RemoveAt(3);
    CHECK(LSheetRowsLibrary::FindOrder(Rows) == ESheetOrder::RightDownUp);
}

TEST_CASE("SheetRows: a flipbook gets a name that a file can have")
{
    FSheetRow Row;
    Row.Sequence = "Hit: heavy";
    Row.Direction = ESheetDirection::UpLeft;
    CHECK(LSheetRowsLibrary::MakeName("Hero", Row) == "Hero_Hit__heavy_UpLeft");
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

TEST_CASE("SheetRows: a sheet of a weapon becomes a layer over what the set has")
{
    TArray<FSheetRow> Rows = LSheetRowsLibrary::Find(MakeSheet("Hero", 2, 2));
    REQUIRE(LSheetRowsLibrary::Read(Rows, "Walk Right, Hit").IsOk());
    Rows[1].bLoop = false;
    MakeFlipbooks(Rows);
    FAnimationSet Set;
    REQUIRE(LSheetRowsLibrary::AddTo(Set, Rows, "", true).IsOk());
    CHECK(Set.Sequences[0].Directions == 2);
    CHECK(Set.Sequences[1].Directions == 1);
    CHECK_FALSE(Set.Sequences[1].bLoop);
    TArray<FSheetRow> Axe = Rows;
    MakeFlipbooks(Axe);
    REQUIRE(LSheetRowsLibrary::AddTo(Set, Axe, "Weapon", true).IsOk());
    REQUIRE(Set.Layers.Num() == 2);
    CHECK(Set.Layers[0] == "Body");
    CHECK(Set.Layers[1] == "Weapon");
    CHECK(Set.Sequences.Num() == 2);
    CHECK(Set.Sequences[0].Pictures.Num() == 4);

    // The same sheet again replaces its pictures
    MakeFlipbooks(Axe);
    REQUIRE(LSheetRowsLibrary::AddTo(Set, Axe, "Weapon", true).IsOk());
    REQUIRE(Set.Sequences[0].Pictures.Num() == 4);
    CHECK(Set.Sequences[0].Pictures[2].Flipbook == Axe[0].Flipbook);
}

TEST_CASE("SheetRows: a direction between two others makes eight, and what was there keeps its side")
{
    TArray<FSheetRow> Rows = LSheetRowsLibrary::Find(MakeSheet("Hero", 2, 2));
    REQUIRE(LSheetRowsLibrary::Read(Rows, "Walk Right, Walk Up").IsOk());
    MakeFlipbooks(Rows);
    FAnimationSet Set;
    REQUIRE(LSheetRowsLibrary::AddTo(Set, Rows, "", false).IsOk());
    CHECK(Set.Sequences[0].Directions == 4);
    TArray<FSheetRow> More = Rows;
    REQUIRE(LSheetRowsLibrary::Read(More, "Walk UpRight, -").IsOk());
    REQUIRE(LSheetRowsLibrary::AddTo(Set, More, "", false).IsOk());
    CHECK(Set.Sequences[0].Directions == 8);
    REQUIRE(Set.Sequences[0].Pictures.Num() == 3);
    CHECK(Set.Sequences[0].Pictures[1].Direction == 2);
    CHECK(Set.Sequences[0].Pictures[2].Direction == 1);
}

TEST_CASE("SheetRows: names for another number of rows are refused")
{
    TArray<FSheetRow> Rows = LSheetRowsLibrary::Find(MakeSheet("Hero", 2, 2));
    CHECK(LSheetRowsLibrary::Read(Rows, "Walk").IsError());
}
