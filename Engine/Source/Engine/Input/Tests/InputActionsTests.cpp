#include "Input/Libraries/LInputActionFileLibrary.h"
#include "Input/Objects/MInputActions.h"
#include "Input/Types/FInputDeviceState.h"

#include "Core/Toml/Types/FTomlNode.h"

#include <doctest/doctest.h>

// Actions read from text, fed with device states made by hand
class MInputActionsTest final
{
public: // Functions
    /** Constructor */
    explicit MInputActionsTest(FStringView Lines)
    {
        const TResult<FInputActionSet> Set =
            LInputActionFileLibrary::Parse(FString::Format("[Contexts.Play]\n{}", Lines), "Test.input");
        REQUIRE(GetLoadError(Lines).IsEmpty());
        REQUIRE(Actions.AddSet(Set.GetValue()).IsOk());
        REQUIRE(Actions.ActivateContext("Play"));
    }

    /** Reads the actions from Devices for a frame of Seconds */
    void Read(const FInputDeviceState& Devices, float Seconds = 0.1f)
    {
        Actions.Update(Devices, Last, Seconds);
        Last = Devices;
    }

    /** The devices with the left stick at Stick */
    [[nodiscard]] static FInputDeviceState MakeStick(FVector2 Stick)
    {
        FInputDeviceState Devices;
        Devices.GamepadAxes[0] = Stick.X;
        Devices.GamepadAxes[1] = Stick.Y;
        return Devices;
    }

    /** The message Lines fail to load with, or empty when they load */
    [[nodiscard]] static FString GetLoadError(FStringView Lines)
    {
        const TResult<FInputActionSet> Set =
            LInputActionFileLibrary::Parse(FString::Format("[Contexts.Play]\n{}", Lines), "Test.input");
        return Set.IsOk() ? FString() : Set.GetError().Message;
    }

public: // Variables
    /** The actions */
    MInputActions Actions;

    /** The devices of the last frame */
    FInputDeviceState Last;
};

TEST_CASE("Input - a stick moves from the end of its dead zone, not from half of its range")
{
    MInputActionsTest Test(R"(
[Contexts.Play.Actions.Move]
Type = "Axis2D"
Bindings = [{ Input = "Gamepad.LeftStick", DeadZone = 0.2 }]
[Contexts.Play.Actions.Turn]
Type = "Axis1D"
Bindings = [{ Input = "Gamepad.LeftStickX", DeadZone = 0.2, bNegate = true }]
)");
    const FInputActionId Move = Test.Actions.FindAction("Move");
    const FInputActionId Turn = Test.Actions.FindAction("Turn");

    Test.Read(MInputActionsTest::MakeStick(FVector2(0.15f, 0.0f)));
    CHECK_FALSE(Test.Actions.IsActive(Move));
    CHECK(Test.Actions.GetAxis(Turn) == 0.0f);

    // 0.4 is a quarter of the way from the dead zone to the end
    Test.Read(MInputActionsTest::MakeStick(FVector2(0.4f, 0.0f)));
    CHECK(Test.Actions.WasPressed(Move));
    CHECK(Test.Actions.GetAxis2D(Move).X == doctest::Approx(0.25f));
    CHECK(Test.Actions.GetAxis(Turn) == doctest::Approx(-0.25f));

    Test.Read(MInputActionsTest::MakeStick(FVector2(1.0f, 0.0f)));
    CHECK(Test.Actions.GetAxis2D(Move).X == doctest::Approx(1.0f));

    Test.Read(MInputActionsTest::MakeStick({}));
    CHECK(Test.Actions.WasReleased(Move));
}

TEST_CASE("Input - one look action takes the mouse as it moved and a stick by the time it is held")
{
    MInputActionsTest Test(R"(
[Contexts.Play.Actions.Look]
Type = "Delta2D"
Bindings = [
    { Input = "Mouse.Motion", Scale = 0.5 },
    { Input = "Gamepad.LeftStick", Scale = 100.0 },
    { Input = "Keyboard.E", Scale = 60.0 },
]
)");
    const FInputActionId Look = Test.Actions.FindAction("Look");

    // Forty pixels are twenty degrees however long the frame took
    FInputDeviceState Mouse;
    Mouse.MouseMotion = FVector2(40.0f, -10.0f);
    Test.Read(Mouse, 0.1f);
    CHECK(Test.Actions.GetAxis2D(Look).Equals(FVector2(20.0f, -5.0f)));
    Test.Read(Mouse, 0.01f);
    CHECK(Test.Actions.GetAxis2D(Look).Equals(FVector2(20.0f, -5.0f)));

    // Half a stick at 100 degrees a second turns five degrees in a tenth of a second
    Test.Read(MInputActionsTest::MakeStick(FVector2(0.5f, 0.0f)), 0.1f);
    CHECK(Test.Actions.GetAxis2D(Look).Equals(FVector2(5.0f, 0.0f)));

    FInputDeviceState Key;
    Key.Keys[static_cast<int32>(EKey::E)] = true;
    Test.Read(Key, 0.1f);
    CHECK(Test.Actions.GetAxis2D(Look).Equals(FVector2(6.0f, 0.0f)));

    Test.Read({});
    CHECK(Test.Actions.WasReleased(Look));
}

TEST_CASE("Input - a key held while a menu closes or opens is not pressed again")
{
    MInputActionsTest Test(R"(
[Contexts.Play.Actions.Jump]
Bindings = [{ Input = "Keyboard.Space", Trigger = "Pressed" }]
[Contexts.Menu]
Priority = 1
[Contexts.Menu.Actions.Accept]
bConsume = true
Bindings = [{ Input = "Keyboard.Space", Trigger = "Pressed" }]
)");
    const FInputActionId Jump = Test.Actions.FindAction("Jump");
    const FInputActionId Accept = Test.Actions.FindAction("Accept");
    FInputDeviceState Space;
    Space.Keys[static_cast<int32>(EKey::Space)] = true;

    // The menu closes on the press, over a play context that stayed on
    REQUIRE(Test.Actions.ActivateContext("Menu"));
    Test.Read(Space);
    CHECK(Test.Actions.WasPressed(Accept));
    CHECK_FALSE(Test.Actions.IsActive(Jump));
    Test.Actions.DeactivateContext("Menu");
    Test.Read(Space);
    CHECK_FALSE(Test.Actions.IsActive(Jump));
    Test.Read({});
    Test.Read(Space);
    CHECK(Test.Actions.WasPressed(Jump));

    // The menu opens on that press
    REQUIRE(Test.Actions.ActivateContext("Menu"));
    Test.Read(Space);
    CHECK_FALSE(Test.Actions.IsActive(Accept));

    // The menu closes on a press, and the play context was off meanwhile
    Test.Actions.DeactivateContext("Play");
    Test.Read({});
    Test.Read(Space);
    CHECK(Test.Actions.WasPressed(Accept));
    Test.Actions.DeactivateContext("Menu");
    REQUIRE(Test.Actions.ActivateContext("Play"));
    Test.Read(Space);
    CHECK_FALSE(Test.Actions.IsActive(Jump));
}

TEST_CASE("Input - an action that consumes a key leaves it to the other actions of its context")
{
    MInputActionsTest Test(R"(
[Contexts.Play.Actions.Fire]
Bindings = [{ Input = "Keyboard.Enter" }]
[Contexts.Menu]
Priority = 1
[Contexts.Menu.Actions.Accept]
bConsume = true
Bindings = [{ Input = "Keyboard.Enter" }]
[Contexts.Menu.Actions.SkipIntro]
Bindings = [{ Input = "Keyboard.Enter" }, { Input = "Keyboard.Space" }]
)");
    REQUIRE(Test.Actions.ActivateContext("Menu"));
    FInputDeviceState Devices;
    Devices.Keys[static_cast<int32>(EKey::Enter)] = true;
    Test.Read(Devices);
    CHECK(Test.Actions.IsActive(Test.Actions.FindAction("Accept")));
    CHECK(Test.Actions.IsActive(Test.Actions.FindAction("SkipIntro")));
    CHECK_FALSE(Test.Actions.IsActive(Test.Actions.FindAction("Fire")));

    // Only the play context is told that something took its key
    int32 Blocked = 0;
    for (const FInputActionEvent& Event : Test.Actions.GetEvents())
    {
        if (Event.Change == EInputActionChange::Blocked)
        {
            ++Blocked;
            CHECK(Event.Action == "Fire");
        }
    }
    CHECK(Blocked == 1);
}

TEST_CASE("Input - a set that is written reads back the same, with the comment at the top")
{
    static constexpr FStringView Comment = "# The controls of the game\n# Two lines of it\n";
    static constexpr FStringView Rest = R"([Contexts.Menu]
Priority = 5
Description = "While a \"menu\" is open"

[Contexts.Menu.Actions.Point]

[Contexts.Play]

[Contexts.Play.Actions.Move]
Type = "Axis2D"
bConsume = true
Bindings = [
    { Input = "Keyboard.W", Axis = "Y" },
    { Input = "Gamepad.LeftStick", DeadZone = 0.15 },
]
)";
    const FString Text = FString::Format("{}\n{}", Comment, Rest);
    const TResult<FInputActionSet> Set = LInputActionFileLibrary::Parse(Text, "Test.input");
    REQUIRE(Set.IsOk());
    CHECK(FTomlNode::ReadComment(Text) == Comment);
    CHECK(LInputActionFileLibrary::Write(*Set, FTomlNode::ReadComment(Text)) == Text);

    // Without a comment, the first table is at the top
    CHECK(FTomlNode::ReadComment(Rest).IsEmpty());
    CHECK(LInputActionFileLibrary::Write(*Set, "") == Rest);
}
