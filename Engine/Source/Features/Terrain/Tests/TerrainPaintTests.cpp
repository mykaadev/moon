#include "MTerrainTest.h"
#include "Terrain/Libraries/LTerrainPaintsLibrary.h"
#include "Terrain/Libraries/LTerrainSculptsLibrary.h"

/** The rectangle of samples from Column and Row on, Columns by Rows large */
static FTerrainRect MakeRect(int32 Column, int32 Row, int32 Columns, int32 Rows)
{
    FTerrainRect Rect;
    Rect.Column = Column;
    Rect.Row = Row;
    Rect.Columns = Columns;
    Rect.Rows = Rows;
    return Rect;
}

TEST_CASE("A sculpt keeps its paint through a file, and a file from before there was paint opens")
{
    FTerrainSculpt Sculpt(65, 65);
    const FTerrainRect Rect = MakeRect(30, 0, 5, 3);
    TArray<float> Shares;
    Shares.SetNum(15, 0.5f);
    LTerrainPaintsLibrary::Cover(Sculpt, Rect, 0, Shares);
    LTerrainPaintsLibrary::Cover(Sculpt, Rect, 9, Shares);
    TArray<uint8> Bytes = LTerrainSculptsLibrary::ToBytes(Sculpt);
    const TResult<FTerrainSculpt> Read = LTerrainSculptsLibrary::FromBytes(Bytes);
    REQUIRE(Read.IsOk());
    CHECK(LTerrainSculptsLibrary::GetKey(*Read) == LTerrainSculptsLibrary::GetKey(Sculpt));
    CHECK(Read->GetPaint(9, 31, 1) == Sculpt.GetPaint(9, 31, 1));
    Bytes.SetNum(Bytes.Num() - 1);
    CHECK(LTerrainSculptsLibrary::FromBytes(Bytes).IsError());

    // The first format ends after the moved tiles
    TArray<uint8> Old = LTerrainSculptsLibrary::ToBytes(FTerrainSculpt(65, 65));
    Old[4] = 1;
    Old.SetNum(Old.Num() - 4);
    CHECK(LTerrainSculptsLibrary::FromBytes(Old).IsOk());
}
