#include "Assets/Meshes/Types/FMeshData.h"
#include "Cloth/Components/CClothComponent.h"
#include "Cloth/Libraries/LClothShapesLibrary.h"
#include "Cloth/Libraries/LClothStepsLibrary.h"
#include "Cloth/Subsystems/SClothsSubsystem.h"
#include "Cloth/Types/FClothState.h"
#include "Core/Math/Types/FRotator.h"
#include "World/Components/CSceneSettingsComponent.h"
#include "World/Components/CSpriteComponent.h"
#include "World/Components/CTransformComponent.h"
#include "World/Objects/MWorld.h"
#include "World/Registries/MComponentRegistry.h"
#include "World/Sprites/Components/CSpritePoseComponent.h"
#include "World/Sprites/Types/FSpritePose.h"
#include "World/Types/FScenePlane.h"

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
        Cloth.Gravity = FVector(0.0f, 0.0f, -980.0f);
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

public: // Variables
    /** The sheet */
    FMeshData Data;

    /** The cloth */
    FClothState Cloth;
};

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

    // Where the scene falls another way, it hangs that way
    Test.Cloth.Gravity = FVector(-980.0f, 0.0f, 0.0f);
    Test.Wait(6.0f);
    CHECK(Test.Cloth.Points[16 * 17 + 8].X < -150.0f);
}

TEST_CASE("Cloth: a cloth stays outside of balls, capsules and boxes, moving ones too")
{
    MClothTest Test(20, 5.0f, EClothHold::TopEdge);
    FSolidBody Ball;
    Ball.Radius = 20.0f;
    Ball.Before.Location = FVector(-60.0f, 0.0f, -60.0f);
    Ball.Now = Ball.Before;
    Test.Cloth.Bodies = {Ball};
    for (int32 Step = 0; Step < 60; ++Step)
    {
        FSolidBody& Body = Test.Cloth.Bodies[0];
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
    FSolidBody Box;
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

TEST_CASE("Cloth: a sprite hangs from its left side in a 2D scene, seen from the front or from above, and turns over when it is mirrored")
{
    MComponentRegistry Types;
    Types.Register<CClothComponent>();
    SClothsSubsystem::RegisterSubsystem(Types);
    for (const EScenePlane Seen : {EScenePlane::Side, EScenePlane::TopDown})
    {
        const TUniquePtr<MWorld> World = MWorld::Create(&Types, EWorldType::Game);
        CSceneSettingsComponent& Scene = World->CreateEntity("World Settings").AddComponent<CSceneSettingsComponent>();
        Scene.bFlat = true;
        Scene.Plane = Seen;
        const FScenePlane Plane = FScenePlane::Of(*World);
        Scene.Gravity = Plane.FromPlane(FVector2(0.0f, -980.0f));
        const FEntity Flag = World->CreateEntity("Flag");
        CTransformComponent& Place = Flag.AddComponent<CTransformComponent>();
        Place.Local.Location = Plane.FromPlane(FVector2(300.0f, 200.0f));
        Place.Local.Rotation = Plane.FromPlaneAngle(0.0f);
        Flag.AddComponent<CSpriteComponent>().Size = FVector2(100.0f, 60.0f);
        CClothComponent& Cloth = Flag.AddComponent<CClothComponent>();
        Cloth.HeldAt = EClothHold::SideEdge;
        Cloth.Damping = 0.6f;
        const auto Wait = [&World](int32 Steps)
        {
            for (int32 Step = 0; Step < Steps; ++Step)
            {
                World->FixedUpdate(1.0f / 60.0f);
                World->Update(1.0f / 60.0f);
            }
        };
        Wait(1);
        REQUIRE(Flag.HasComponent<CSpritePoseComponent>());
        const FSpritePose First = *Flag.GetComponent<CSpritePoseComponent>().Pose;
        REQUIRE(First.Points.Num() == First.Columns * First.Rows);
        CHECK(First.Points[0].Equals(FVector2(250.0f, 230.0f), 1.0f));
        CHECK(First.Points.Last().Equals(FVector2(350.0f, 170.0f), 1.0f));

        // The side that is held stays, and the other one hangs below it
        Wait(240);
        const FSpritePose Hanging = *Flag.GetComponent<CSpritePoseComponent>().Pose;
        CHECK(Hanging.Points[0].Equals(FVector2(250.0f, 230.0f), 1.0f));
        CHECK(Hanging.Points[Hanging.Columns - 1].Y < 160.0f);

        // Mirrored, it is held at its other side, and hangs there already
        Flag.EditComponent<CSpriteComponent>().bMirror = true;
        Wait(1);
        const FSpritePose Turned = *Flag.GetComponent<CSpritePoseComponent>().Pose;
        CHECK(Turned.Points[0].Equals(FVector2(350.0f, 230.0f), 1.0f));
        CHECK(Turned.Points[Turned.Columns - 1].Equals(FVector2(600.0f, 0.0f) + Hanging.Points[Hanging.Columns - 1] * FVector2(-1.0f, 1.0f), 3.0f));
    }
}
