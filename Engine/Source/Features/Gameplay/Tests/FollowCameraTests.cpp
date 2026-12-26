#include "Gameplay/Cameras/Behaviors/BFollowCameraBehavior.h"
#include "Physics3D/Components/CCollider3DComponent.h"
#include "World/Components/CCameraComponent.h"
#include "World/Components/CTransformComponent.h"
#include "MGameplayTest.h"

// A follow camera that looks along X, and what it follows
class MFollowCameraTest final
{
public: // Functions
    /** A camera in Test at Place, as the editor places one */
    [[nodiscard]] static BFollowCameraBehavior& MakeCamera(const MGameplayTest& Test, const FVector& Place = FVector(-450.0f, 0.0f, 150.0f))
    {
        const FEntity Camera = Test.Make("Camera", Place);
        Camera.AddComponent<CCameraComponent>().Projection = ECameraProjection::Perspective;
        return Camera.AddBehavior<BFollowCameraBehavior>();
    }

    /** Where the camera of Follow is drawn */
    [[nodiscard]] static FVector GetDrawn(const BFollowCameraBehavior& Follow)
    {
        return Follow.GetEntity().ComputeDrawnTransform().Location;
    }
};

TEST_CASE("Gameplay - the follow camera is behind where its target is drawn, between two steps too")
{
    const MGameplayTest Test;
    const FEntity Target = Test.Make("Target", {});
    BFollowCameraBehavior& Camera = MFollowCameraTest::MakeCamera(Test);
    Camera.Follow(Target);
    Test.Frame({});
    for (int32 Index = 0; Index < 200; ++Index)
    {
        Target.EditComponent<CTransformComponent>().Local.Location.X += 10.0f;
        Test.Step();
        Test.Frame({}, {}, 0.5f);
    }

    // It lags behind a steady target by the same distance at every blend, so nothing shakes
    const float Lag = Target.ComputeDrawnTransform().Location.X - MFollowCameraTest::GetDrawn(Camera).X;
    for (const float Blend : {0.0f, 0.5f, 0.9f})
    {
        CAPTURE(Blend);
        const FVector Before = MFollowCameraTest::GetDrawn(Camera);
        Test.Frame({}, {}, Blend);
        CHECK(MFollowCameraTest::GetDrawn(Camera).Equals(Camera.GetEntity().ComputeWorldTransform().Location));
        CHECK(MFollowCameraTest::GetDrawn(Camera).X >= Before.X - 10.0f);
    }
    CHECK(Lag > 450.0f);
    CHECK(Lag < 520.0f);
}

TEST_CASE("Gameplay - the follow camera stays on the near side of a wall, and looks through what it is told to")
{
    const MGameplayTest Test;
    const FEntity Wall = Test.MakeBox(FVector(-200.0f, 0.0f, 150.0f), FVector(20.0f, 2000.0f, 2000.0f));
    const FEntity Target = Test.Make("Target", {});
    BFollowCameraBehavior& Camera = MFollowCameraTest::MakeCamera(Test);
    Camera.Follow(Target);
    Test.Step(2);
    Test.Frame({});
    CHECK(MFollowCameraTest::GetDrawn(Camera).X > -190.0f);
    CHECK(MFollowCameraTest::GetDrawn(Camera).X < -100.0f);

    // Falling along a wall, the point it turns around lags behind
    for (int32 Index = 0; Index < 30; ++Index)
    {
        Target.EditComponent<CTransformComponent>().Local.Location.Z -= 20.0f;
        Test.Step();
        Test.Frame({});
        CHECK(MFollowCameraTest::GetDrawn(Camera).X > -190.0f);
    }

    // Without the wall it goes back slowly, not at once
    Test.World->DestroyEntity(Wall);
    Test.Step(2);
    Test.Frame({});
    CHECK(MFollowCameraTest::GetDrawn(Camera).X > -300.0f);
    Test.Frames(120, {});
    CHECK(MFollowCameraTest::GetDrawn(Camera).X == doctest::Approx(-450.0f).epsilon(0.01));
}

TEST_CASE("Gameplay - the follow camera looks through the layer that it passes")
{
    for (const bool bPassed : {false, true})
    {
        CAPTURE(bPassed);
        const MGameplayTest Test;
        Test.MakeBox(FVector(-200.0f, 0.0f, 150.0f), FVector(20.0f, 200.0f, 200.0f)).EditComponent<CCollider3DComponent>().Layer = "Crates";
        BFollowCameraBehavior& Camera = MFollowCameraTest::MakeCamera(Test);
        MGameplayTest::Set(Camera, bPassed ? "PassedLayer = \"Crates\"" : "PassedLayer = \"Other\"");
        Camera.Follow(Test.Make("Target", {}));
        Test.Step(2);
        Test.Frame({});
        CHECK((MFollowCameraTest::GetDrawn(Camera).X < -440.0f) == bPassed);
    }
}

TEST_CASE("Gameplay - the follow camera finds the player when one comes, and the next one after it goes")
{
    const MGameplayTest Test;
    Test.MakeGround();
    BFollowCameraBehavior& Camera = MFollowCameraTest::MakeCamera(Test);
    Test.Frames(5, {});
    const FEntity First = Test.MakePlayer(FVector(1000.0f, 0.0f, 0.0f)).GetEntity();
    Test.Frames(3, {});
    CHECK(MFollowCameraTest::GetDrawn(Camera).X == doctest::Approx(550.0f).epsilon(0.01));

    Test.World->DestroyEntity(First);
    Test.Frames(3, {});
    Test.MakePlayer(FVector(-1000.0f, 0.0f, 0.0f));
    Test.Frames(3, {});
    CHECK(MFollowCameraTest::GetDrawn(Camera).X == doctest::Approx(-1450.0f).epsilon(0.01));
}

TEST_CASE("Gameplay - the mouse turns the follow camera while the player is in control, and the player walks that way")
{
    const MGameplayTest Test;
    Test.MakeGround();
    const FEntity Entity = Test.MakePlayer({}).GetEntity();
    BCharacterBehavior& Player = *Entity.FindBehavior<BCharacterBehavior>();

    // Another camera is viewed, so the mouse is not for this one
    BFollowCameraBehavior& Camera = MFollowCameraTest::MakeCamera(Test);
    const FEntity Other = Test.Make("Other Camera", {});
    Other.AddComponent<CCameraComponent>().Priority = 1;
    Test.Frames(3, {});
    CHECK_FALSE(Test.Input.IsMouseCaptured());
    Camera.GetEntity().EditComponent<CCameraComponent>().Priority = 2;
    Test.Frames(3, {});
    REQUIRE(Test.Input.IsMouseCaptured());
    Test.Frame({}, FVector2(90.0f, 0.0f));
    Test.Step();
    Test.Frame({});
    CHECK(MFollowCameraTest::GetDrawn(Camera).Y == doctest::Approx(-450.0f).epsilon(0.02));
    Test.Frames(30, {MGameplayTest::KeyW});
    CHECK(Player.GetVelocity().Y > 300.0f);

    // Off, such as for a menu: the mouse is free, and the camera still follows
    Player.FindBehavior<BPlayerControlBehavior>()->SetEnabled(false);
    Test.Frames(3, {});
    CHECK_FALSE(Test.Input.IsMouseCaptured());
    Player.Teleport(FVector(5000.0f, 0.0f, 0.0f));
    Test.Frames(3, {});
    CHECK(MFollowCameraTest::GetDrawn(Camera).X == doctest::Approx(5000.0f).epsilon(0.01));
}