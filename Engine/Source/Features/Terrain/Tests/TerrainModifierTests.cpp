#include "MTerrainTest.h"
#include "Terrain/Components/CTerrainComponent.h"
#include "Terrain/Components/CTerrainModifierComponent.h"
#include "Terrain/Libraries/LTerrainPaintsLibrary.h"
#include "Terrain/Libraries/LTerrainSculptsLibrary.h"
#include "Terrain/Objects/MTerrainModifiers.h"
#include "World/Components/CTransformComponent.h"
#include "World/Splines/Components/CSplineComponent.h"
#include "World/Splines/Types/FSplinePoint.h"

/** A modifier under Terrain at Place that works on Area with Action */
template <typename AreaType, typename ActionType>
static FEntity AddModifier(
    const MTerrainTest& Test, FEntity Terrain, const FVector& Place, const AreaType& Area, const ActionType& Action)
{
    const FEntity Entity = Test.World->CreateEntity("Modifier");
    Entity.AddComponent<CTransformComponent>().Local.Location = Place;
    CTerrainModifierComponent Modifier;
    Modifier.Area = Area;
    Modifier.Actions.Add(Action);
    Modifier.Falloff = 200.0f;
    Entity.AddComponent(Modifier);
    Entity.SetParent(Terrain);
    return Entity;
}

/** The height of the ground of Terrain that shows at X and Y */
static float GetHeight(const MTerrainTest& Test, FEntity Terrain, float X, float Y)
{
    return LTerrainSurfaceLibrary::SampleHeight(*Test.Terrains->FindGround(Terrain), FVector2(X, Y));
}

TEST_CASE("A modifier changes the ground in its area, moves with its entity, and goes away with it")
{
    MTerrainTest Test;
    const FEntity Terrain = Test.MakeTerrain();
    FTerrainCircleArea Circle;
    Circle.Radius = 500.0f;
    FTerrainRaiseAction Raise;
    Raise.Height = 300.0f;
    const FEntity Hill = AddModifier(Test, Terrain, FVector(1000.0f, 0.0f, 0.0f), Circle, Raise);
    Test.Step(3);
    CHECK(GetHeight(Test, Terrain, 1000.0f, 0.0f) == doctest::Approx(300.0f));
    CHECK(GetHeight(Test, Terrain, 1600.0f, 0.0f) > 0.0f);
    CHECK(GetHeight(Test, Terrain, 1600.0f, 0.0f) < 300.0f);
    CHECK(GetHeight(Test, Terrain, 1800.0f, 0.0f) == 0.0f);

    // The moved ground builds only the chunks it left and those it came to
    const int32 Before = Test.Terrains->GetBuildCount(Terrain);
    Hill.EditComponent<CTransformComponent>().Local.Location = FVector(-1000.0f, 0.0f, 0.0f);
    Test.Step(3);
    CHECK(GetHeight(Test, Terrain, 1000.0f, 0.0f) == 0.0f);
    CHECK(GetHeight(Test, Terrain, -1000.0f, 0.0f) == doctest::Approx(300.0f));
    CHECK(Test.Terrains->GetBuildCount(Terrain) - Before <= 8);

    Hill.SetActive(false);
    (void)Terrain.EditComponent<CTerrainComponent>();
    Test.Step(3);
    CHECK(GetHeight(Test, Terrain, -1000.0f, 0.0f) == 0.0f);
}

TEST_CASE("The ground that something new lies on leaves out what it does itself")
{
    MTerrainTest Test;
    const FEntity Terrain = Test.MakeTerrain();
    FTerrainCircleArea Circle;
    Circle.Radius = 500.0f;
    FTerrainRaiseAction Raise;
    Raise.Height = 300.0f;
    const FEntity Hill = AddModifier(Test, Terrain, FVector::Zero(), Circle, Raise);
    Raise.Height = 50.0f;
    const FEntity Step = AddModifier(Test, Terrain, FVector::Zero(), Circle, Raise);
    Test.Step(3);
    CHECK(Test.Terrains->FindHeight(Terrain, FVector2::Zero(), FEntity()).Get(0.0f) == doctest::Approx(350.0f));
    CHECK(Test.Terrains->FindHeight(Terrain, FVector2::Zero(), Hill).Get(0.0f) == doctest::Approx(50.0f));
    CHECK(Test.Terrains->FindHeight(Terrain, FVector2::Zero(), Step).Get(0.0f) == doctest::Approx(300.0f));
}

TEST_CASE("Modifiers work in their order, on top of what brushes made, which stays as it is")
{
    MTerrainTest Test;
    const FEntity Terrain = Test.MakeTerrain();
    Test.Step();
    FTerrainGround Ground = Test.Sculpts->GetGround(Terrain.GetComponent<CTerrainComponent>()).StealValue();
    FTerrainBrush Brush;
    Brush.Radius = 1500.0f;
    MTerrainTest::Sculpt(Ground, Brush, FVector::Zero(), 1.0f);
    Test.Sculpts->Show(Terrain, Ground);
    Test.Step(3);
    const float Hill = GetHeight(Test, Terrain, 0.0f, 0.0f);
    CHECK(Hill > 100.0f);

    FTerrainBoxArea Box;
    Box.Size = FVector2(1000.0f, 1000.0f);
    FTerrainFlattenAction Flatten;
    FTerrainRaiseAction Raise;
    Raise.Height = 50.0f;
    const FEntity Flat = AddModifier(Test, Terrain, FVector(0.0f, 0.0f, 20.0f), Box, Flatten);
    const FEntity Up = AddModifier(Test, Terrain, FVector::Zero(), Box, Raise);
    Test.Step(3);
    CHECK(GetHeight(Test, Terrain, 0.0f, 0.0f) == doctest::Approx(70.0f));
    Up.EditComponent<CTerrainModifierComponent>().Order = -1;
    Test.Step(3);
    CHECK(GetHeight(Test, Terrain, 0.0f, 0.0f) == doctest::Approx(20.0f));

    // What brushes made is still there, and what shows cannot be taken for it
    const FTerrainGround Kept = Test.Sculpts->GetGround(Terrain.GetComponent<CTerrainComponent>()).StealValue();
    CHECK(LTerrainSurfaceLibrary::SampleHeight(Kept, FVector2::Zero()) == doctest::Approx(Hill));
    CHECK(Test.Terrains->FindGround(Terrain)->bModified);
    Test.Sculpts->Show(Terrain, *Test.Terrains->FindGround(Terrain));
    Test.Step(3);
    CHECK(GetHeight(Test, Terrain, 0.0f, 0.0f) == doctest::Approx(20.0f));
    Flat.Destroy();
    Up.Destroy();
    (void)Terrain.EditComponent<CTerrainComponent>();
    Test.Step(3);
    CHECK(GetHeight(Test, Terrain, 0.0f, 0.0f) == doctest::Approx(Hill));
}

TEST_CASE("A road follows its spline: flat across, at the height of its points, and painted")
{
    MTerrainTest Test;
    const FEntity Terrain = Test.MakeTerrain();
    Terrain.EditComponent<CTerrainComponent>().Layers.SetNum(3);
    const FEntity Road = AddModifier(Test, Terrain, FVector::Zero(), FTerrainSplineArea(), FTerrainFlattenAction());
    FTerrainPaintAction Paint;
    Paint.Surface = 3;
    Road.EditComponent<CTerrainModifierComponent>().Actions.Add(Paint);
    CSplineComponent Spline;
    Spline.Points = {FSplinePoint(FVector(-2000.0f, 0.0f, 100.0f), 600.0f), FSplinePoint(FVector(2000.0f, 0.0f, 300.0f), 600.0f)};
    Road.AddComponent(Spline);
    Test.Step(3);
    CHECK(GetHeight(Test, Terrain, 0.0f, 0.0f) == doctest::Approx(200.0f).epsilon(0.02));
    CHECK(GetHeight(Test, Terrain, 0.0f, 250.0f) == doctest::Approx(200.0f).epsilon(0.02));
    CHECK(GetHeight(Test, Terrain, 1000.0f, -250.0f) == doctest::Approx(250.0f).epsilon(0.02));
    CHECK(GetHeight(Test, Terrain, 0.0f, 600.0f) == 0.0f);
    const TSharedPtr<const FTerrainGround> Ground = Test.Terrains->FindGround(Terrain);
    CHECK(Ground->Sculpt->GetPaint(2, 64, 64) == 255);
    CHECK(Ground->Sculpt->GetPaint(2, 64 + 12, 64) == 0);

    // A spline without points changes nothing, not even where the entity is
    const TArray<FSplinePoint> Points = Spline.Points;
    Road.EditComponent<CSplineComponent>().Points.Clear();
    Test.Step(3);
    CHECK(GetHeight(Test, Terrain, 0.0f, 0.0f) == 0.0f);
    CHECK_FALSE(LTerrainPaintsLibrary::HasPaint(*Test.Terrains->FindGround(Terrain)->Sculpt));
    Road.EditComponent<CSplineComponent>().Points = Points;

    // A point that moves takes the road along
    Road.EditComponent<CSplineComponent>().Points[1].Location = FVector(2000.0f, 2000.0f, 300.0f);
    Test.Step(3);
    CHECK(GetHeight(Test, Terrain, 1500.0f, 0.0f) == 0.0f);
}

TEST_CASE("What is worked out piece by piece equals what is worked out at once")
{
    MTerrainTest Test;
    const FEntity Terrain = Test.MakeTerrain();
    FTerrainNoiseAction Noise;
    Noise.Noise.Scale = 900.0f;
    (void)AddModifier(Test, Terrain, FVector::Zero(), FTerrainWholeArea(), Noise);
    FTerrainCircleArea Circle;
    FTerrainSmoothAction Smooth;
    Smooth.Reach = 3;
    const FEntity Even = AddModifier(Test, Terrain, FVector(-900.0f, 300.0f, 0.0f), Circle, Smooth);
    FTerrainPaintAction Paint;
    Paint.Slope = FVector2(10.0f, 90.0f);
    Paint.Ragged = 100.0f;
    (void)AddModifier(Test, Terrain, FVector(400.0f, 200.0f, 0.0f), Circle, Paint);
    MTerrainModifiers Slow;
    FTerrainGround Ground = Test.Sculpts->GetGround(Terrain.GetComponent<CTerrainComponent>()).StealValue();
    CHECK(Slow.Gather(Terrain));
    FTerrainGround First = Ground;
    Slow.Apply(First, nullptr, *Test.Loader);
    const int32 All = Slow.GetTileCount();
    CHECK(All == 81);
    CHECK_FALSE(Slow.Gather(Terrain));

    // A stroke and a moved modifier work out some tiles, and the others stay
    Even.EditComponent<CTransformComponent>().Local.Location = FVector(-500.0f, 300.0f, 0.0f);
    FTerrainBrush Brush;
    Brush.Radius = 300.0f;
    MTerrainTest::Sculpt(Ground, Brush, FVector(1500.0f, 1500.0f, 0.0f), 1.0f);
    CHECK(Slow.Gather(Terrain));
    FTerrainGround Second = Ground;
    Slow.Apply(Second, nullptr, *Test.Loader);
    CHECK(Slow.GetTileCount() - All < 60);
    MTerrainModifiers Fresh;
    (void)Fresh.Gather(Terrain);
    FTerrainGround Whole = Ground;
    Fresh.Apply(Whole, nullptr, *Test.Loader);
    CHECK(LTerrainSculptsLibrary::GetKey(*Second.Sculpt) == LTerrainSculptsLibrary::GetKey(*Whole.Sculpt));
    CHECK(LTerrainSculptsLibrary::GetKey(*First.Sculpt) != LTerrainSculptsLibrary::GetKey(*Whole.Sculpt));
}
