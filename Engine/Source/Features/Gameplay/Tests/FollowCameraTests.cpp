#include "Gameplay/Cameras/Behaviors/BFollowCameraBehavior.h"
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