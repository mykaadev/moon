
#include "World/Components/CCameraComponent.h"
#include "World/Components/CTransformComponent.h"
#include "MGameplayTest.h"

TEST_CASE("Gameplay - the player walks where the viewed camera looks")
{
    const MGameplayTest Test;
    Test.MakeGround();
    BCharacterBehavior& Player = Test.MakePlayer({});
    Test.Step(2);

    // It looks along Y and down, as from behind and above
    FRotator Facing;
    Facing.Yaw = 90.0f;
    Facing.Pitch = -40.0f;
    const FEntity Camera = Test.Make("Camera", FVector(0.0f, -400.0f, 400.0f));
    Camera.AddComponent<CCameraComponent>();
    Camera.EditComponent<CTransformComponent>().Local.Rotation = Facing.ToQuat();
    Test.Frames(60, {MGameplayTest::KeyW});
    const FVector Forward = MGameplayTest::GetLocation(Player);
    CHECK(Forward.Y > 250.0f);
    CHECK(LMathLibrary::Abs(Forward.X) < 1.0f);

    // Running right is along -X for this camera, and faster
    Test.Frames(60, {MGameplayTest::KeyD, MGameplayTest::KeyLeftShift});
    const FVector Right = MGameplayTest::GetLocation(Player) - Forward;
    CHECK(Right.X < -500.0f);
    Test.Frames(60, {});
    CHECK(Player.GetVelocity().Length() < 1.0f);
}

TEST_CASE("Gameplay - a jump asked for in a frame without a step still comes")
{
    const MGameplayTest Test;
    Test.MakeGround();
    const BCharacterBehavior& Player = Test.MakePlayer({});
    Test.Step(2);
    REQUIRE(Player.IsOnGround());
    Test.Frame({MGameplayTest::KeySpace});
    Test.Frame({});
    CHECK(Player.IsOnGround());
    Test.Step();
    CHECK_FALSE(Player.IsOnGround());
}

TEST_CASE("Gameplay - the actions are off once the player is destroyed")
{
    const MGameplayTest Test;
    const BCharacterBehavior& Player = Test.MakePlayer({});
    Test.Step(2);
    REQUIRE(Test.Input.IsContextActive("Play"));
    Player.GetEntity().Destroy();
    CHECK_FALSE(Test.Input.IsContextActive("Play"));
    CHECK(BPlayerControlBehavior::FindPlayer(*Test.World) == nullptr);
}

TEST_CASE("Gameplay - the control passes from one character to another, in either order")
{
    for (const bool bOffFirst : {true, false})
    {
        CAPTURE(bOffFirst);
        const MGameplayTest Test;
        Test.MakeGround();
        BCharacterBehavior& First = Test.MakePlayer({});
        BCharacterBehavior& Second = Test.MakePlayer(FVector(0.0f, 500.0f, 0.0f));
        BPlayerControlBehavior& Old = *First.FindBehavior<BPlayerControlBehavior>();
        BPlayerControlBehavior& New = *Second.FindBehavior<BPlayerControlBehavior>();
        New.SetEnabled(false);
        Test.Frames(30, {MGameplayTest::KeyW});
        CHECK(First.GetVelocity().X > 300.0f);
        CHECK(Second.GetVelocity().X == 0.0f);
        CHECK(BPlayerControlBehavior::FindPlayer(*Test.World) == &Old);

        // Off and on in the same step, or one step apart
        (bOffFirst ? Old : New).SetEnabled(!bOffFirst);
        Test.Frames(1, {MGameplayTest::KeyW});
        (bOffFirst ? New : Old).SetEnabled(bOffFirst);
        Test.Frames(30, {MGameplayTest::KeyW});
        CHECK(First.GetVelocity().X == 0.0f);
        CHECK(Second.GetVelocity().X > 300.0f);
        CHECK(BPlayerControlBehavior::FindPlayer(*Test.World) == &New);

        // Off, such as for a menu: nothing moves, and the actions are off
        New.SetEnabled(false);
        Test.Frames(30, {MGameplayTest::KeyW});
        CHECK(Second.GetVelocity().X == 0.0f);
        CHECK_FALSE(Test.Input.IsContextActive("Play"));
    }
}