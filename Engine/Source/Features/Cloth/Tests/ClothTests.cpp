#include "Assets/Meshes/Types/FMeshData.h"
#include "Assets/Meshes/Types/FMeshPose.h"
#include "Cloth/Libraries/LClothShapesLibrary.h"
#include "Cloth/Libraries/LClothStepsLibrary.h"
#include "Cloth/Types/FClothState.h"
#include "Core/Math/Types/FRotator.h"

#include <doctest/doctest.h>

// A square sheet that hangs in the plane of Y and Z, with one cloth made of it
class MClothTest final
{
public: // Functions
    /** A sheet of Cells squares across and down, each Cell centimeters wide, held at HeldAt. Its origin is the middle of its top */
    MClothTest(int32 Cells, float Cell, EClothHold HeldAt)
    {
        const float Half = static_cast<float>(Cells) * Cell * 0.5f;
        for (int32 Row = 0; Row <= Cells; ++Row)
        {
            for (int32 Column = 0; Column <= Cells; ++Column)
            {
                FMeshVertex& Vertex = Data.Vertices.Emplace();
                Vertex.Position = FVector(0.0f, static_cast<float>(Column) * Cell - Half, static_cast<float>(Row) * -Cell);
                Vertex.Normal = FVector(1.0f, 0.0f, 0.0f);
            }
        }
        for (int32 Square = 0; Square < Cells * Cells; ++Square)
        {
            const uint32 First = static_cast<uint32>(Square / Cells * (Cells + 1) + Square % Cells);
            const uint32 Below = First + static_cast<uint32>(Cells) + 1;
            for (const uint32 Index : {First, Below, First + 1, First + 1, Below, Below + 1})
            {
                Data.Indices.Add(Index);
            }
        }
        FMeshSection& Section = Data.Sections.Emplace();
        Section.IndexCount = static_cast<uint32>(Data.Indices.Num());
        Data.Materials.Add(FMeshMaterial());
        Cloth.Settings.HeldAt = HeldAt;
        Cloth.Shape = LClothShapesLibrary::Make(Data, FVector::One(), HeldAt).GetValue();
        LClothStepsLibrary::Reset(Cloth);
    }

    /** Lets Seconds pass, each step with the entity where it is */
    void Wait(float Seconds)
    {
        static constexpr float StepTime = 1.0f / 60.0f;
        for (float Passed = 0.0f; Passed < Seconds; Passed += StepTime)
        {
            LClothStepsLibrary::Step(Cloth, StepTime);
            Cloth.PlaceBefore = Cloth.Place;
        }
    }

    /** How many times as long as at rest its longest thread is */
    [[nodiscard]] float GetStretch() const
    {
        float Most = 0.0f;
        for (const FClothShape::FThreads& Four : Cloth.Shape.Edges)
        {
            for (int32 Lane = 0; Lane < 4 && Four.A[Lane] != Four.B[Lane]; ++Lane)
            {
                Most = LMathLibrary::Max(Most, (Cloth.Points[Four.A[Lane]] - Cloth.Points[Four.B[Lane]]).Length() / Four.Length[Lane]);
            }
        }
        return Most;
    }

    /** How many points the entity holds */
    [[nodiscard]] int32 GetHeldCount() const
    {
        int32 Count = 0;
        for (const float Free : Cloth.Shape.Free)
        {
            Count += Free == 0.0f ? 1 : 0;
        }
        return Count;
    }

public: // Variables
    /** The sheet */
    FMeshData Data;

    /** The cloth */
    FClothState Cloth;
};

TEST_CASE("Cloth: a cloth holds the edge or the corners that it is told to")
{
    CHECK(MClothTest(8, 10.0f, EClothHold::TopEdge).GetHeldCount() == 9);
    CHECK(MClothTest(8, 10.0f, EClothHold::SideEdge).GetHeldCount() == 9);
    CHECK(MClothTest(8, 10.0f, EClothHold::Nothing).GetHeldCount() == 0);
    const MClothTest Top(8, 10.0f, EClothHold::TopCorners);
    CHECK(Top.GetHeldCount() == 2);
    CHECK(Top.Cloth.Shape.Free[0] == 0.0f);
    CHECK(Top.Cloth.Shape.Free[8] == 0.0f);
    const MClothTest Side(8, 10.0f, EClothHold::SideCorners);
    CHECK(Side.GetHeldCount() == 2);
    CHECK(Side.Cloth.Shape.Free[8] == 0.0f);
    CHECK(Side.Cloth.Shape.Free[80] == 0.0f);

    // A model marks what it holds with a material
    MClothTest Marked(8, 10.0f, EClothHold::Model);
    CHECK(Marked.GetHeldCount() == 0);
    Marked.Data.Materials[0].bClothHeld = true;
    CHECK(LClothShapesLibrary::Make(Marked.Data, FVector::One(), EClothHold::Model).GetValue().Free[40] == 0.0f);
}

TEST_CASE("Cloth: a cloth without wind hangs down from what holds it, and does not stretch")
{
    MClothTest Test(16, 10.0f, EClothHold::TopEdge);
    Test.Cloth.Place.Rotation = FRotator(90.0f, 0.0f, 0.0f).ToQuat();
    Test.Cloth.PlaceBefore = Test.Cloth.Place;
    LClothStepsLibrary::Reset(Test.Cloth);
    Test.Cloth.Settings.Damping = 0.6f;
    Test.Wait(6.0f);
    CHECK(Test.GetStretch() < 1.05f);
    const FVector Lowest = Test.Cloth.Points[16 * 17 + 8];
    CHECK(Lowest.Z < -150.0f);
    CHECK(Lowest.Z > -165.0f);
    CHECK(LMathLibrary::Abs(Lowest.X) < 10.0f);
    CHECK(Test.Cloth.Points[0] == Test.Cloth.Place.TransformPosition(Test.Cloth.Shape.Rest[0]));
}

TEST_CASE("Cloth: wind lifts a cloth, light cloth more, and a storm does not tear it")
{
    const auto GetLift = [](float Weight, float Speed)
    {
        MClothTest Test(12, 10.0f, EClothHold::TopEdge);
        Test.Cloth.Settings.Weight = Weight;
        Test.Cloth.Air = FVector(Speed, 0.0f, 0.0f);
        Test.Wait(4.0f);
        CHECK(Test.GetStretch() < 1.25f);
        return Test.Cloth.Points[12 * 13 + 6].Z + 120.0f;
    };
    const float Heavy = GetLift(2.0f, 500.0f);
    const float Light = GetLift(0.2f, 500.0f);
    CHECK(Heavy < 40.0f);
    CHECK(Light > Heavy + 10.0f);
    CHECK(GetLift(0.1f, 4000.0f) > 60.0f);
}

TEST_CASE("Cloth: a cloth stays outside of balls, capsules and boxes, moving ones too")
{
    MClothTest Test(20, 5.0f, EClothHold::TopEdge);
    FClothBody Ball;
    Ball.Radius = 20.0f;
    Ball.Before.Location = FVector(-60.0f, 0.0f, -60.0f);
    Ball.Now = Ball.Before;
    Test.Cloth.Bodies = {Ball};
    for (int32 Step = 0; Step < 60; ++Step)
    {
        FClothBody& Body = Test.Cloth.Bodies[0];
        Body.Before = Body.Now;
        Body.Now.Location.X += 1.0f;
        LClothStepsLibrary::Step(Test.Cloth, 1.0f / 60.0f);
    }
    for (const FVector& Point : Test.Cloth.Points)
    {
        CHECK((Point - FVector(0.0f, 0.0f, -60.0f)).Length() > 20.0f);
    }
    CHECK(Test.Cloth.Points[12 * 21 + 10].X > 15.0f);

    // It comes to lie on a box
    MClothTest Falling(12, 10.0f, EClothHold::Nothing);
    Falling.Cloth.Place.Rotation = FRotator(90.0f, 0.0f, 0.0f).ToQuat();
    Falling.Cloth.PlaceBefore = Falling.Cloth.Place;
    LClothStepsLibrary::Reset(Falling.Cloth);
    FClothBody Box;
    Box.HalfSize = FVector(200.0f, 200.0f, 10.0f);
    Box.Now.Location = FVector(0.0f, 0.0f, -60.0f);
    Box.Before = Box.Now;
    Falling.Cloth.Bodies = {Box};
    Falling.Wait(3.0f);
    for (const FVector& Point : Falling.Cloth.Points)
    {
        CHECK(Point.Z > -50.0f);
        CHECK(Point.Z < -40.0f);
    }
}

TEST_CASE("Cloth: a teleport takes a cloth along as it hangs")
{
    MClothTest Test(8, 10.0f, EClothHold::SideEdge);
    Test.Wait(1.0f);
    const FVector Before = Test.Cloth.Points[72];
    FTransform There;
    There.Location = FVector(5000.0f, 0.0f, 300.0f);
    LClothStepsLibrary::Carry(Test.Cloth, Test.Cloth.Place, There);
    CHECK((Test.Cloth.Points[72] - Before - There.Location).Length() < 0.01f);
}

TEST_CASE("Cloth: a cloth at rest gives the corners of its mesh back, at any scale")
{
    MClothTest Test(6, 10.0f, EClothHold::TopEdge);
    const FVector Scale(1.0f, 2.0f, 0.5f);
    const FClothShape Shape = LClothShapesLibrary::Make(Test.Data, Scale, EClothHold::TopEdge).GetValue();
    FTransform Transform;
    Transform.Location = FVector(100.0f, 20.0f, 30.0f);
    Transform.Rotation = FRotator(0.0f, 30.0f, 0.0f).ToQuat();
    Transform.Scale = Scale;
    TArray<FVector> Points;
    for (const FMeshVertex& Vertex : Test.Data.Vertices)
    {
        Points.Add(Transform.TransformPosition(Vertex.Position));
    }
    const TArray<FPosedCorner> Corners = LClothShapesLibrary::MakeCorners(Shape, Points, Transform);
    REQUIRE(Corners.Num() == Test.Data.Vertices.Num());
    for (int32 Index = 0; Index < Corners.Num(); ++Index)
    {
        CHECK((Corners[Index].Position - Test.Data.Vertices[Index].Position).Length() < 0.01f);
        CHECK((Corners[Index].Normal - Test.Data.Vertices[Index].Normal).Length() < 0.01f);
    }
}
