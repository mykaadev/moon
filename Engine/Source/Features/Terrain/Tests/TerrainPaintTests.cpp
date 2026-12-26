#include "MTerrainTest.h"
#include "Terrain/Components/CTerrainComponent.h"
#include "Terrain/Libraries/LTerrainFillLibrary.h"
#include "Terrain/Libraries/LTerrainPaintsLibrary.h"
#include "Terrain/Libraries/LTerrainSculptsLibrary.h"
#include "World/Components/CStaticMeshComponent.h"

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

/** Ground with six surfaces */
static FEntity MakeLayered(const MTerrainTest& Test)
{
    const FEntity Terrain = Test.MakeTerrain();
    Terrain.EditComponent<CTerrainComponent>().Layers.SetNum(6);
    return Terrain;
}

/** The images that the chunks of Terrain paint with */
static TArray<FAssetId> FindPaint(const MTerrainTest& Test, FEntity Terrain)
{
    for (const FEntity Child : LGeneratedChildrenLibrary::Gather(Terrain))
    {
        if (const CStaticMeshComponent* const Mesh = Child.FindComponent<CStaticMeshComponent>())
        {
            return Test.Loader->FindMeshData(Mesh->Mesh)->Materials[0].LayerPaint;
        }
    }
    return {};
}

TEST_CASE("Paint covers what lies under it, keeps the sum of its weights, and comes off again")
{
    FTerrainSculpt Sculpt(65, 65);
    const FTerrainRect Rect = MakeRect(14, 14, 4, 4);
    TArray<float> Shares;
    Shares.SetNum(16, 1.0f);
    LTerrainPaintsLibrary::Cover(Sculpt, Rect, 15, Shares);
    CHECK(Sculpt.GetPaint(15, 14, 14) == 255);
    CHECK(Sculpt.GetPaint(15, 17, 17) == 255);
    CHECK(Sculpt.GetPaint(15, 18, 17) == 0);
    CHECK(LTerrainPaintsLibrary::FindSurface(Sculpt, 14, 14) == 15);
    CHECK(LTerrainPaintsLibrary::FindSurface(Sculpt, 0, 0) == IndexNone);
    CHECK_FALSE(LTerrainSculptsLibrary::HasMoved(Sculpt));

    // Half of another surface leaves half of the first, however small the steps are
    TArray<float> Little;
    Little.SetNum(16, 0.002f);
    for (int32 Step = 0; Step < 346; ++Step)
    {
        LTerrainPaintsLibrary::Cover(Sculpt, Rect, 2, Little, static_cast<uint64>(Step));
    }
    float First = 0.0f;
    float Second = 0.0f;
    for (const uint8 Weight : LTerrainPaintsLibrary::Read(Sculpt, Rect, 15))
    {
        First += static_cast<float>(Weight) / 16.0f;
    }
    for (const uint8 Weight : LTerrainPaintsLibrary::Read(Sculpt, Rect, 2))
    {
        Second += static_cast<float>(Weight) / 16.0f;
    }
    CHECK(First == doctest::Approx(127.5f).epsilon(0.1));
    CHECK(Second == doctest::Approx(127.5f).epsilon(0.1));
    CHECK(Sculpt.GetPaint(15, 15, 15) + Sculpt.GetPaint(2, 15, 15) <= 255);

    LTerrainPaintsLibrary::Uncover(Sculpt, Rect, Shares);
    CHECK_FALSE(LTerrainPaintsLibrary::HasPaint(Sculpt));
    CHECK(LTerrainPaintsLibrary::GetKey(Sculpt) == 0);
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

TEST_CASE("The brush Paint covers ground of the right slope, and Unpaint takes it off")
{
    // Flat on one half, steep on the other
    FTerrainGround Ground = MTerrainTest::MakeGround();
    LTerrainFillLibrary::Shape(Ground, [](const FVector& Point)
    {
        return FVector(Point.X, Point.Y, LMathLibrary::Max(Point.X, 0.0f) * 2.0f);
    });
    const uint64 Shape = LTerrainSculptsLibrary::GetShapeKey(*Ground.Sculpt);
    FTerrainBrush Brush;
    Brush.Kind = ETerrainBrush::Paint;
    Brush.Surface = 3;
    Brush.Radius = 1500.0f;
    Brush.Falloff = 0.0f;
    Brush.Strength = 1.0f;
    Brush.Slope = FVector2(0.0f, 30.0f);
    MTerrainTest::Sculpt(Ground, Brush, FVector::Zero(), 2.0f);
    const FVector2 Flat = LTerrainSurfaceLibrary::ToGrid(Ground, FVector2(-800.0f, 0.0f));
    const FVector2 Steep = LTerrainSurfaceLibrary::ToGrid(Ground, FVector2(800.0f, 0.0f));
    const auto Painted = [&Ground](FVector2 Place)
    {
        return Ground.Sculpt->GetPaint(3, LMathLibrary::RoundToInt(Place.X), LMathLibrary::RoundToInt(Place.Y));
    };
    CHECK(Painted(Flat) > 250);
    CHECK(Painted(Steep) == 0);
    CHECK(LTerrainSculptsLibrary::GetShapeKey(*Ground.Sculpt) == Shape);

    Brush.Kind = ETerrainBrush::Unpaint;
    MTerrainTest::Sculpt(Ground, Brush, FVector::Zero(), 2.0f);
    CHECK(Painted(Flat) < 5);
}

TEST_CASE("Painting changes pixels, and builds no chunk again")
{
    MTerrainTest Test;
    const FEntity Terrain = MakeLayered(Test);
    Test.Step(3);
    const TArray<FAssetId> Images = FindPaint(Test, Terrain);
    REQUIRE(Images.Num() == 2);
    CHECK(Test.Loader->FindImage(Images[1])->Width == 1);
    const int32 Before = Test.Terrains->GetBuildCount(Terrain);

    FTerrainGround Ground = *Test.Terrains->FindGround(Terrain);
    FTerrainBrush Brush;
    Brush.Kind = ETerrainBrush::Paint;
    Brush.Surface = 5;
    Brush.Strength = 1.0f;
    MTerrainTest::Sculpt(Ground, Brush, FVector::Zero(), 3.0f);
    Test.Sculpts->Show(Terrain, Ground);
    Test.Step(3);
    CHECK(FindPaint(Test, Terrain) == Images);
    const FImage* const Image = Test.Loader->FindImage(Images[1]);
    REQUIRE(Image != nullptr);
    REQUIRE(Image->Width == 129);
    CHECK(Image->Pixels[(64 * 129 + 64) * 4 + 1] == Ground.Sculpt->GetPaint(5, 64, 64));
    CHECK(Image->Pixels[(64 * 129 + 64) * 4 + 1] > 250);
    CHECK(Test.Terrains->GetBuildCount(Terrain) == Before);

    // Another stroke changes only the pixels under it
    (void)Test.Loader->TakeImageChanges();
    MTerrainTest::Sculpt(Ground, Brush, FVector(-3000.0f, 3000.0f, 0.0f), 0.5f);
    Test.Sculpts->Show(Terrain, Ground);
    Test.Step(3);
    int32 Changed = 0;
    for (const FImageChange& Change : Test.Loader->TakeImageChanges())
    {
        CHECK_FALSE(Change.bNew);
        for (const FImageArea& Area : Change.Areas)
        {
            Changed += Area.Width * Area.Height;
        }
    }
    CHECK(Changed > 0);
    CHECK(Changed <= 48 * 48);

    // Another surface color changes every chunk's material, and no chunk's triangles
    Terrain.EditComponent<CTerrainComponent>().Layers[0].Color = FColor(200, 10, 10, 255);
    Test.Step(3);
    CHECK(Test.Terrains->GetBuildCount(Terrain) == Before);

    // What goes away lets its images go
    Terrain.Destroy();
    Test.Step(3);
    CHECK(Test.Loader->FindImage(Images[1]) == nullptr);
}
