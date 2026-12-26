#include "Core/Math/Types/FRandomStream.h"
#include "Rendering/Libraries/LLightCullingLibrary.h"
#include "Rendering/Libraries/LLightGridsLibrary.h"
#include "Rendering/Types/RenderingTypes.h"

#include <doctest/doctest.h>

// The size of the pictures the test views cover, in pixels
static constexpr FVector2 ViewportSize = FVector2(1600.0f, 900.0f);

// A point light at Position that ends at Range
static FDrawLight MakePoint(const FVector& Position, float Range)
{
    FDrawLight Light;
    Light.Position = Position;
    Light.Range = Range;
    return Light;
}

// A spot light at Position that shines along Direction, HalfAngle degrees to each side
static FDrawLight MakeSpot(const FVector& Position, const FVector& Direction, float Range, float HalfAngle)
{
    FDrawLight Light = MakePoint(Position, Range);
    Light.Direction = Direction.GetSafeNormal();
    Light.CosOuter = LMathLibrary::Cos(LMathLibrary::DegreesToRadians(HalfAngle));
    Light.CosInner = 1.0f;
    return Light;
}

// A view that looks along Rotation's forward axis, 1000 cm high without perspective
static FSceneView MakeView(ECameraProjection Projection, const FQuat& Rotation = FQuat::Identity())
{
    FSceneView View;
    View.Projection = Projection;
    View.Rotation = Rotation;
    View.ViewSize = 1000.0f;
    return View;
}

// The grid of Lights over View
static FLightGrid Build(const FSceneView& View, TArrayView<const FDrawLight> Lights)
{
    return LLightGridsLibrary::Build(
        Lights, View.GetViewProjection(ViewportSize), View.GetForward(), View.IsPerspective());
}

// The point of View at Across and Down, each from -1 to 1, and Depth
static FVector GetPoint(const FSceneView& View, float Across, float Down, float Depth)
{
    const FVector2 Half = View.GetShownSize(ViewportSize, Depth) * 0.5f;
    return View.Rotation.RotateVector(FVector(Depth, Across * Half.X, -Down * Half.Y));
}

// True when the cell of Grid that holds Position names light Index
static bool IsNamed(const FLightGrid& Grid, const FVector& Position, uint32 Index)
{
    const int32 Cell = LLightGridsLibrary::FindCell(Grid, Position);
    if (Cell == IndexNone)
    {
        return false;
    }
    const FLightGridCell& Run = Grid.Cells[Cell];
    for (uint32 Place = 0; Place < Run.Count; ++Place)
    {
        if (Grid.Lights[static_cast<int32>(Run.First + Place)] == Index)
        {
            return true;
        }
    }
    return false;
}

// True when Light gives light at Position, by the shader's rule
static bool IsLit(const FDrawLight& Light, const FVector& Position)
{
    const FVector Offset = Position - Light.Position;
    const float Distance = Offset.Length();
    return Distance < Light.Range
        && (Light.CosOuter < -1.0f || FVector::DotProduct(Offset, Light.Direction) > Light.CosOuter * Distance);
}

// Lights of both kinds, spread over what View sees and a little past it
static TArray<FDrawLight> ScatterLights(const FSceneView& View, FRandomStream& Random, int32 Count)
{
    TArray<FDrawLight> Lights;
    for (int32 Index = 0; Index < Count; ++Index)
    {
        const float Depth = View.IsPerspective() ? 20.0f * LMathLibrary::Exp2(Random.FloatInRange(0.0f, 9.0f))
                                                 : Random.FloatInRange(-4000.0f, 4000.0f);
        const FVector Position =
            GetPoint(View, Random.FloatInRange(-1.3f, 1.3f), Random.FloatInRange(-1.3f, 1.3f), Depth);
        const float Range = Random.FloatInRange(20.0f, 900.0f);
        const FVector Direction =
            FVector(Random.FloatInRange(-1.0f, 1.0f), Random.FloatInRange(-1.0f, 1.0f), Random.FloatInRange(-1.0f, 1.0f));
        Lights.Add(Index % 2 == 0 ? MakePoint(Position, Range)
                                  : MakeSpot(Position, Direction, Range, Random.FloatInRange(2.0f, 90.0f)));
    }
    return Lights;
}

TEST_CASE("Light grid - each lit point's cell names every light that reaches it, in both projections")
{
    const FQuat Turned = FQuat::FromAxisAngle(FVector(0.3f, -0.5f, 0.8f).GetSafeNormal(), 1.1f);
    for (const ECameraProjection Projection : {ECameraProjection::Perspective, ECameraProjection::Orthographic})
    {
        const FSceneView View = MakeView(Projection, Turned);
        FRandomStream Random(7);
        const TArray<FDrawLight> Lights = ScatterLights(View, Random, 200);
        const FLightGrid Grid = Build(View, Lights);
        CHECK(Grid.FullCells == 0);
        int32 LitCount = 0;
        int32 MissedCount = 0;
        for (int32 Sample = 0; Sample < 20000; ++Sample)
        {
            const float Depth = View.IsPerspective() ? 10.0f * LMathLibrary::Exp2(Random.FloatInRange(0.0f, 11.0f))
                                                     : Random.FloatInRange(-5000.0f, 5000.0f);
            const FVector Point = GetPoint(View, Random.FloatInRange(-1.0f, 1.0f), Random.FloatInRange(-1.0f, 1.0f), Depth);
            for (int32 Index = 0; Index < Lights.Num(); ++Index)
            {
                if (IsLit(Lights[Index], Point))
                {
                    ++LitCount;
                    MissedCount += IsNamed(Grid, Point, static_cast<uint32>(Index)) ? 0 : 1;
                }
            }
        }
        CHECK(LitCount > 1000);
        CHECK(MissedCount == 0);
    }
}

TEST_CASE("Light grid - a small light reaches the cells around it only")
{
    const FSceneView View = MakeView(ECameraProjection::Perspective);
    const FDrawLight Lights[] = {
        MakePoint(GetPoint(View, 0.5f, -0.5f, 2000.0f), 50.0f), MakePoint(GetPoint(View, 0.0f, 0.0f, 20000.0f), 50.0f)};
    const FLightGrid Grid = Build(View, Lights);
    CHECK(IsNamed(Grid, Lights[0].Position, 0));
    CHECK_FALSE(IsNamed(Grid, Lights[0].Position, 1));
    CHECK_FALSE(IsNamed(Grid, GetPoint(View, -0.5f, -0.5f, 2000.0f), 0));
    CHECK_FALSE(IsNamed(Grid, GetPoint(View, 0.5f, 0.5f, 2000.0f), 0));
    CHECK_FALSE(IsNamed(Grid, GetPoint(View, 0.5f, -0.5f, 1000.0f), 0));
    CHECK_FALSE(IsNamed(Grid, GetPoint(View, 0.5f, -0.5f, 4000.0f), 0));

    // 50 cm at 20 m covers at most a cell to each side, in a slice or two
    int32 CellCount = 0;
    for (const uint32 Light : Grid.Lights)
    {
        CellCount += Light == 0 ? 1 : 0;
    }
    CHECK(CellCount <= 18);
}

TEST_CASE("Light grid - a light around the eye lights the points right in front of it")
{
    const FSceneView View = MakeView(ECameraProjection::Perspective);
    const FDrawLight Lights[] = {MakePoint(FVector(-20.0f, 0.0f, 0.0f), 300.0f), MakePoint(FVector(5000.0f, 0.0f, 0.0f), 100.0f)};
    const FLightGrid Grid = Build(View, Lights);
    CHECK(IsNamed(Grid, FVector(1.0f, 0.0f, 0.0f), 0));
    CHECK(IsNamed(Grid, GetPoint(View, 0.9f, 0.9f, 60.0f), 0));
    CHECK_FALSE(IsNamed(Grid, FVector(1.0f, 0.0f, 0.0f), 1));
}

TEST_CASE("Light grid - a spot light does not reach the cells behind it or beside its cone")
{
    const FSceneView View = MakeView(ECameraProjection::Perspective);
    const FVector Position = GetPoint(View, 0.0f, 0.0f, 2000.0f);
    const FDrawLight Lights[] = {MakeSpot(Position, View.Rotation.RotateVector(FVector::Right()), 800.0f, 10.0f)};
    const FLightGrid Grid = Build(View, Lights);
    CHECK(IsNamed(Grid, Position + FVector::Right() * 600.0f, 0));
    CHECK_FALSE(IsNamed(Grid, Position - FVector::Right() * 300.0f, 0));
    CHECK_FALSE(IsNamed(Grid, Position + FVector(0.0f, 100.0f, 500.0f), 0));
    CHECK_FALSE(IsNamed(Grid, Position + FVector(700.0f, 100.0f, 0.0f), 0));
}

TEST_CASE("Light grid - a cell names its lights in their own order, and points past every light have no cell")
{
    const FSceneView View = MakeView(ECameraProjection::Perspective);
    TArray<FDrawLight> Lights;
    for (int32 Index = 0; Index < 40; ++Index)
    {
        Lights.Add(MakePoint(GetPoint(View, 0.0f, 0.0f, 1000.0f + static_cast<float>(Index)), 300.0f));
    }
    const FLightGrid Grid = Build(View, Lights);
    const int32 Cell = LLightGridsLibrary::FindCell(Grid, Lights[0].Position);
    REQUIRE(Cell != IndexNone);
    const FLightGridCell& Run = Grid.Cells[Cell];
    REQUIRE(Run.Count == 40);
    for (uint32 Place = 0; Place < Run.Count; ++Place)
    {
        CHECK(Grid.Lights[static_cast<int32>(Run.First + Place)] == Place);
    }
    CHECK(Grid.MostInCell == 40);
    CHECK(LLightGridsLibrary::FindCell(Grid, GetPoint(View, 0.0f, 0.0f, 50000.0f)) == IndexNone);
    CHECK(LLightGridsLibrary::FindCell(Build(View, {}), Lights[0].Position) == IndexNone);
}

TEST_CASE("Light grid - a full cell keeps the lights nearest the eye, and is counted once")
{
    const FSceneView View = MakeView(ECameraProjection::Perspective);
    TArray<FDrawLight> Lights;
    for (int32 Index = 0; Index < FLightGrid::MaxCellLights + 50; ++Index)
    {
        Lights.Add(MakePoint(GetPoint(View, 0.0f, 0.0f, 1000.0f + static_cast<float>(Index) * 0.1f), 1.0f));
    }

    // Two lights far away stretch the slices, so that one cell in depth holds all of the first ones
    Lights.Add(MakePoint(GetPoint(View, 0.0f, 0.0f, 900000.0f), 1.0f));
    const FLightGrid Grid = Build(View, Lights);
    const int32 Cell = LLightGridsLibrary::FindCell(Grid, Lights[0].Position);
    REQUIRE(Cell != IndexNone);
    CHECK(Grid.Cells[Cell].Count == static_cast<uint32>(FLightGrid::MaxCellLights));
    CHECK(IsNamed(Grid, Lights[0].Position, 0));
    CHECK(IsNamed(Grid, Lights[0].Position, static_cast<uint32>(FLightGrid::MaxCellLights - 1)));
    CHECK_FALSE(IsNamed(Grid, Lights[0].Position, static_cast<uint32>(FLightGrid::MaxCellLights)));
    CHECK(Grid.FullCells >= 1);
    CHECK(Grid.FullCells <= 8);
}

TEST_CASE("Light culling - a view keeps more than 32 lights, nearest first, and leaves out those it cannot see")
{
    const FSceneView View = MakeView(ECameraProjection::Perspective);
    TArray<FDrawLight> Lights;
    for (int32 Index = 0; Index < 500; ++Index)
    {
        Lights.Add(MakePoint(GetPoint(View, 0.0f, 0.0f, 6000.0f - static_cast<float>(Index) * 10.0f), 100.0f));
        Lights.Add(MakePoint(FVector(-1000.0f - static_cast<float>(Index), 0.0f, 0.0f), 100.0f));
    }
    int32 Dropped = 0;
    LLightCullingLibrary::Select(Lights, View.GetViewProjection(ViewportSize).GetViewPlanes(), Dropped);
    REQUIRE(Lights.Num() == 500);
    CHECK(Dropped == 0);
    for (int32 Index = 1; Index < Lights.Num(); ++Index)
    {
        CHECK(Lights[Index - 1].Position.X < Lights[Index].Position.X);
    }
}
