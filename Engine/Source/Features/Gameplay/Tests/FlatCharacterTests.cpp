#include "Core/Jobs/Objects/MJobSystem.h"
#include "Gameplay/Cameras/Behaviors/BFollowCameraBehavior.h"
#include "Physics2D/Components/CBody2DComponent.h"
#include "Physics2D/Components/CCollider2DComponent.h"
#include "Physics2D/Subsystems/SPhysics2DSubsystem.h"
#include "World/Components/CCameraComponent.h"
#include "World/Components/CSpriteComponent.h"
#include "World/Scenes/Libraries/LSceneLibrary.h"
#include "World/Types/FScenePlane.h"
#include "MGameplayTest.h"

// A 2D scene that is seen from the side or from above, with places on its plane
class MFlatGameplayTest final
{
public: // Functions
    /** Constructor */
    explicit MFlatGameplayTest(EScenePlane Seen)
    {
        Test.World->AddSubsystem<SPhysics2DSubsystem>(ETickGroup::Physics);
        CSceneSettingsComponent& Settings = LSceneLibrary::FindSettings(*Test.World).EditComponent<CSceneSettingsComponent>();
        Settings.bFlat = true;
        Settings.Plane = Seen;
        Plane = FScenePlane::Of(*Test.World);
    }

    /** A box of Size around Place; Static when nothing moves it */
    FEntity MakeBox(FVector2 Place, FVector2 Size, EBody2DType Type = EBody2DType::Static) const
    {
        const FEntity Box = Test.Make("Box", Plane.FromPlane(Place));
        Box.SetWorldPlace(Plane.FromPlane(Place), Plane.FromPlaneAngle(0.0f));
        CCollider2DComponent& Collider = Box.AddComponent<CCollider2DComponent>();
        Collider.Shape = ECollider2DShape::Box;
        Collider.Size = Size;
        Collider.Density = 1.0f;
        if (Type != EBody2DType::Static)
        {
            Box.AddComponent<CBody2DComponent>().Type = Type;
        }
        return Box;
    }

    /** What the player controls, with its feet at Place, a little before the plane so that it is drawn over it */
    BCharacterBehavior& MakePlayer(FVector2 Place) const
    {
        const bool bSide = Plane.Plane == EScenePlane::Side;
        const FEntity Entity = Test.Make("Player", Plane.FromPlane(Place, Depth));
        Entity.AddComponent<CSpriteComponent>();
        CCollider2DComponent& Collider = Entity.AddComponent<CCollider2DComponent>();
        Collider.Shape = bSide ? ECollider2DShape::Capsule : ECollider2DShape::Circle;
        Collider.Radius = 35.0f;
        Collider.Height = 180.0f;
        Collider.Offset = bSide ? FVector2(0.0f, 90.0f) : FVector2();
        CBody2DComponent& Body = Entity.AddComponent<CBody2DComponent>();
        Body.Type = EBody2DType::Kinematic;
        Body.GravityScale = 2.0f;
        BCharacterBehavior& Character = Entity.AddBehavior<BCharacterBehavior>();
        Entity.AddBehavior<BPlayerControlBehavior>();
        return Character;
    }

    /** Where Entity is on the plane */
    [[nodiscard]] FVector2 GetPlace(FEntity Entity) const { return Plane.ToPlane(Entity.ComputeWorldTransform().Location); }

public: // Variables
    /** How far before the plane the player is drawn */
    static constexpr float Depth = 5.0f;

    /** The world */
    MGameplayTest Test;

    /** The plane of its scene */
    FScenePlane Plane;
};

TEST_CASE("In a 2D scene seen from the side, a character climbs a step, pushes a crate, jumps and lands, and a follow camera goes along")
{
    const MFlatGameplayTest Flat(EScenePlane::Side);
    const MGameplayTest& Test = Flat.Test;
    Flat.MakeBox(FVector2(0.0f, -50.0f), FVector2(10000.0f, 100.0f));
    Flat.MakeBox(FVector2(300.0f, 10.0f), FVector2(200.0f, 20.0f));
    const FEntity Crate = Flat.MakeBox(FVector2(700.0f, 40.0f), FVector2(80.0f, 80.0f), EBody2DType::Dynamic);
    BCharacterBehavior& Player = Flat.MakePlayer({});
    const FEntity Camera = Test.Make("Camera", Flat.Plane.FromPlane({}, -700.0f));
    Camera.AddComponent<CCameraComponent>();
    Camera.AddBehavior<BFollowCameraBehavior>();
    Test.Frames(5, {});
    REQUIRE(Player.IsOnGround());

    // To the right it goes over the step and moves the crate, and forward is nowhere
    Test.Frames(150, {MGameplayTest::KeyD, MGameplayTest::KeyW});
    CHECK(Player.IsOnGround());
    CHECK(Flat.GetPlace(Player.GetEntity()).X > 600.0f);
    CHECK(Flat.GetPlace(Player.GetEntity()).Y == doctest::Approx(0.0f).epsilon(0.02));
    CHECK(Flat.GetPlace(Crate).X > 720.0f);
    CHECK_FALSE(Player.GetEntity().GetComponent<CSpriteComponent>().bMirror);
    CHECK(Flat.GetPlace(Camera).X > 500.0f);
    CHECK(Flat.Plane.GetDepth(Camera.ComputeWorldTransform().Location) == doctest::Approx(-700.0f));

    // It lands where it jumped from, still before the plane, and its picture looks to where it goes
    Test.Frames(1, {MGameplayTest::KeySpace});
    Test.Frames(5, {});
    CHECK_FALSE(Player.IsOnGround());
    CHECK(Flat.GetPlace(Player.GetEntity()).Y > 20.0f);
    Player.GetEntity().FindBehavior<BPlayerControlBehavior>()->SetEnabled(false);
    for (int32 Index = 0; Index < 120; ++Index)
    {
        Player.Move(Flat.Plane.FromPlane(FVector2(-1.0f, 0.0f)));
        Test.Step();
    }
    CHECK(Player.IsOnGround());
    CHECK(Player.GetEntity().GetComponent<CSpriteComponent>().bMirror);
    CHECK(MGameplayTest::GetLocation(Player).X == MFlatGameplayTest::Depth);

    // It jumps up through a platform that is one way, and stands on it
    const FVector2 Below = Flat.GetPlace(Player.GetEntity());
    Flat.MakeBox(Below + FVector2(0.0f, 60.0f), FVector2(400.0f, 20.0f)).EditComponent<CCollider2DComponent>().bOneWay = true;
    Player.Move({});
    Test.Step(30);
    CHECK(Flat.GetPlace(Player.GetEntity()).Y == doctest::Approx(Below.Y).epsilon(0.02));
    Player.Jump();
    Test.Step(120);
    CHECK(Player.IsOnGround());
    CHECK(Flat.GetPlace(Player.GetEntity()).Y == doctest::Approx(Below.Y + 70.0f).epsilon(0.02));

    // It drops down through that again, but not through solid ground
    for (int32 Index = 0; Index < 2; ++Index)
    {
        Player.DropDown();
        Test.Step(60);
        CHECK(Player.IsOnGround());
        CHECK(Flat.GetPlace(Player.GetEntity()).Y == doctest::Approx(Below.Y).epsilon(0.02));
    }
}

TEST_CASE("In a 2D scene seen from above, a character walks in all directions, slides along a wall and never falls")
{
    const MFlatGameplayTest Flat(EScenePlane::TopDown);
    Flat.MakeBox(FVector2(0.0f, 300.0f), FVector2(10000.0f, 100.0f));
    const BCharacterBehavior& Player = Flat.MakePlayer({});
    Flat.Test.Frames(120, {MGameplayTest::KeyW, MGameplayTest::KeyD});
    const FVector2 Place = Flat.GetPlace(Player.GetEntity());
    CHECK(Place.X > 300.0f);
    CHECK(Place.Y > 200.0f);
    CHECK(Place.Y < 217.0f);
    CHECK(MGameplayTest::GetLocation(Player).Z == doctest::Approx(MFlatGameplayTest::Depth));
}
