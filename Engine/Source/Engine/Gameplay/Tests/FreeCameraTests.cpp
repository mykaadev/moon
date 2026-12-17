#include "Cameras/MFreeCamera.h"
#include "MGameplayTest.h"

TEST_CASE("Gameplay - the free camera has the keys only while the world is seen through it")
{
    const MGameplayTest Test;
    const TResult<FInputActionSet> Actions = FInputActionFile::Parse(R"(
[Contexts.FreeCamera.Actions.FreeCameraMove]
Type = "Axis2D"
Bindings = [{ Input = "Keyboard.W", Axis = "Y" }]
[Contexts.FreeCamera.Actions.FreeCameraLift]
Type = "Axis1D"
Bindings = [{ Input = "Keyboard.Space" }]
[Contexts.FreeCamera.Actions.FreeCameraLook]
Type = "Axis2D"
Bindings = [{ Input = "Gamepad.RightStick" }]
[Contexts.FreeCamera.Actions.FreeCameraFast]
Bindings = [{ Input = "Keyboard.LeftShift" }]
)", "FreeCamera.input");
    REQUIRE(Actions.IsOk());
    REQUIRE(Test.Input.AddActions(Actions.GetValue()).IsOk());
    const MEntity Flown = Test.Make("Flown", {});
    Flown.AddComponent<FCameraComponent>();
    const MFreeCamera& Free = Flown.AddBehavior<MFreeCamera>();
    const MEntity Other = Test.Make("Other", {});
    Other.AddComponent<FCameraComponent>().Priority = -1;

    Test.Frames(60, {MGameplayTest::KeyW});
    const float Flew = MGameplayTest::GetLocation(Free).X;
    CHECK(Flew > 800.0f);
    CHECK(Test.Input.IsContextActive("FreeCamera"));

    // The view goes to the other camera: this one stays, and the keys are free again
    Other.EditComponent<FCameraComponent>().Priority = 1;
    Test.Frames(30, {MGameplayTest::KeyW});
    CHECK(MGameplayTest::GetLocation(Free).X == Flew);
    CHECK_FALSE(Test.Input.IsContextActive("FreeCamera"));
}
