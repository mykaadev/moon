#include "Assets/Registries/MAssetTypeRegistry.h"
#include "Input/Libraries/LInputActionFileLibrary.h"
#include "Input/Objects/MInputActions.h"
#include "Input/Subsystems/SInputSubsystem.h"
#include "Input/Types/FInputAssetTypes.h"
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

TEST_CASE("Input - an on or off action fires when a trigger is half pressed")
{
    MInputActionsTest Test(R"(
[Contexts.Play.Actions.Fire]
Bindings = [{ Input = "Gamepad.RightTrigger" }]
)");
    const FInputActionId Fire = Test.Actions.FindAction("Fire");
    FInputDeviceState Devices;
    Devices.GamepadAxes[5] = 0.4f;
    Test.Read(Devices);
    CHECK_FALSE(Test.Actions.IsActive(Fire));
    Devices.GamepadAxes[5] = 0.6f;
    Test.Read(Devices);
    CHECK(Test.Actions.WasPressed(Fire));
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

TEST_CASE("Input - a key that steps a value counts its whole scale once")
{
    MInputActionsTest Test(R"(
[Contexts.Play.Actions.Zoom]
Type = "Delta1D"
Bindings = [
    { Input = "Mouse.Wheel", Scale = 50.0 },
    { Input = "Keyboard.R", Trigger = "Pressed", Scale = 50.0 },
]
)");
    const FInputActionId Zoom = Test.Actions.FindAction("Zoom");
    FInputDeviceState Devices;
    Devices.MouseWheel = -2.0f;
    Test.Read(Devices);
    CHECK(Test.Actions.GetAxis(Zoom) == doctest::Approx(-100.0f));

    FInputDeviceState Key;
    Key.Keys[static_cast<int32>(EKey::R)] = true;
    Test.Read(Key);
    CHECK(Test.Actions.GetAxis(Zoom) == doctest::Approx(50.0f));
    Test.Read(Key);
    CHECK(Test.Actions.GetAxis(Zoom) == 0.0f);
}

TEST_CASE("Input - the mouse's axes drive one-axis actions, right and up positive")
{
    MInputActionsTest Test(R"(
[Contexts.Play.Actions.Turn]
Type = "Delta1D"
Bindings = [{ Input = "Mouse.MotionX" }]
[Contexts.Play.Actions.Tilt]
Type = "Delta1D"
Bindings = [{ Input = "Mouse.MotionY" }]
[Contexts.Play.Actions.Wrong]
Type = "Delta1D"
Bindings = [{ Input = "Mouse.MotionY", Axis = "Y" }]
)");
    FInputDeviceState Devices;
    Devices.MouseMotion = FVector2(7.0f, 3.0f);
    Test.Read(Devices);
    CHECK(Test.Actions.GetAxis(Test.Actions.FindAction("Turn")) == doctest::Approx(7.0f));
    CHECK(Test.Actions.GetAxis(Test.Actions.FindAction("Tilt")) == doctest::Approx(3.0f));

    // A one-axis action has no Y, so it stays off rather than on with nothing to read
    CHECK_FALSE(Test.Actions.IsActive(Test.Actions.FindAction("Wrong")));
}

TEST_CASE("Input - a menu that takes a stick or the mouse takes each of its axes")
{
    MInputActionsTest Test(R"(
Priority = 0
[Contexts.Play.Actions.Turn]
Type = "Axis1D"
Bindings = [{ Input = "Gamepad.LeftStickX" }]
[Contexts.Play.Actions.Spin]
Type = "Delta1D"
Bindings = [{ Input = "Mouse.MotionX" }]
[Contexts.Menu]
Priority = 1
[Contexts.Menu.Actions.Point]
Type = "Axis2D"
bConsume = true
Bindings = [{ Input = "Gamepad.LeftStick" }]
[Contexts.Menu.Actions.Drag]
Type = "Delta2D"
bConsume = true
Bindings = [{ Input = "Mouse.Motion" }]
)");
    FInputDeviceState Devices = MInputActionsTest::MakeStick(FVector2(1.0f, 0.0f));
    Devices.MouseMotion = FVector2(5.0f, 0.0f);
    Test.Read(Devices);
    CHECK(Test.Actions.GetAxis(Test.Actions.FindAction("Turn")) == doctest::Approx(1.0f));
    CHECK(Test.Actions.GetAxis(Test.Actions.FindAction("Spin")) == doctest::Approx(5.0f));

    REQUIRE(Test.Actions.ActivateContext("Menu"));
    Test.Read(Devices);
    CHECK(Test.Actions.GetAxis(Test.Actions.FindAction("Turn")) == 0.0f);
    CHECK(Test.Actions.GetAxis(Test.Actions.FindAction("Spin")) == 0.0f);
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

TEST_CASE("Input - a context that goes on again forgets how its keys were before")
{
    MInputActionsTest Test(R"(
[Contexts.Play.Actions.Throw]
Bindings = [{ Input = "Keyboard.R", Trigger = "Released" }]
[Contexts.Play.Actions.Open]
Bindings = [{ Input = "Keyboard.F", Trigger = "Hold", HoldSeconds = 0.25 }]
)");
    const FInputActionId Throw = Test.Actions.FindAction("Throw");
    const FInputActionId Open = Test.Actions.FindAction("Open");
    FInputDeviceState Keys;
    Keys.Keys[static_cast<int32>(EKey::R)] = true;
    Keys.Keys[static_cast<int32>(EKey::F)] = true;
    Test.Read(Keys, 0.2f);
    Test.Actions.DeactivateContext("Play");

    // Both keys went up while it was off, and F went down again as it went on
    Test.Read({});
    REQUIRE(Test.Actions.ActivateContext("Play"));
    Keys.Keys[static_cast<int32>(EKey::R)] = false;
    Test.Read(Keys, 0.1f);
    CHECK_FALSE(Test.Actions.IsActive(Throw));
    CHECK_FALSE(Test.Actions.IsActive(Open));
    Test.Read(Keys, 0.2f);
    CHECK(Test.Actions.WasPressed(Open));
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

TEST_CASE("Input - the wheel counts every notch of a frame once")
{
    SInputSubsystem Input;
    const TResult<FInputActionSet> Set = LInputActionFileLibrary::Parse(R"(
[Contexts.Play.Actions.Zoom]
Type = "Delta1D"
Bindings = [{ Input = "Mouse.Wheel" }]
)", "Test.input");
    REQUIRE(Set.IsOk());
    REQUIRE(Input.AddActions(Set.GetValue()).IsOk());
    Input.ActivateContext("Play");
    const FInputActionId Zoom = Input.FindAction("Zoom");

    Input.BeginFrame();
    Input.OnMouseWheel(1.0f);
    Input.OnMouseWheel(1.0f);
    Input.OnFrame(0.1f);
    CHECK(Input.GetAxis(Zoom) == doctest::Approx(2.0f));

    Input.BeginFrame();
    Input.OnFrame(0.1f);
    CHECK(Input.GetAxis(Zoom) == 0.0f);
}

TEST_CASE("Input - the mouse turns actions only while the game holds it")
{
    SInputSubsystem Input;
    const TResult<FInputActionSet> Set = LInputActionFileLibrary::Parse(R"(
[Contexts.Play.Actions.Look]
Type = "Delta2D"
Bindings = [{ Input = "Mouse.Motion" }]
)", "Test.input");
    REQUIRE(Set.IsOk());
    REQUIRE(Input.AddActions(Set.GetValue()).IsOk());
    Input.ActivateContext("Play");
    const FInputActionId Look = Input.FindAction("Look");

    Input.BeginFrame();
    Input.OnMouseMotion(FVector2(10.0f, 4.0f));
    Input.OnFrame(0.1f);
    CHECK(Input.GetAxis2D(Look) == FVector2::Zero());

    // Asked for in one frame, held from the next. Down on the desk is down for the action too
    Input.CaptureMouse();
    Input.BeginFrame();
    Input.OnMouseMotion(FVector2(10.0f, 4.0f));
    Input.OnFrame(0.1f);
    CHECK(Input.GetAxis2D(Look).Equals(FVector2(10.0f, -4.0f)));
}

TEST_CASE("Input - a file says what is wrong with a mouse binding")
{
    CHECK(MInputActionsTest::GetLoadError(R"(
[Contexts.Play.Actions.Look]
Type = "Axis2D"
Bindings = [{ Input = "Mouse.Motion" }]
)").Contains("Delta2D"));
    CHECK(MInputActionsTest::GetLoadError(R"(
[Contexts.Play.Actions.Zoom]
Type = "Delta1D"
Bindings = [{ Input = "Mouse.Wheel", Trigger = "Pressed" }]
)").Contains("no Trigger"));
    CHECK(MInputActionsTest::GetLoadError(R"(
[Contexts.Play.Actions.Zoom]
Type = "Delta1D"
Bindings = [{ Input = "Mouse.Motion" }]
)").Contains("Mouse.MotionX"));
    CHECK(MInputActionsTest::GetLoadError(R"(
[Contexts.Play.Actions.Look]
Type = "Delta2D"
Bindings = [{ Input = "Mouse.Motion", Scale = -1.0 }]
)").Contains("bNegate"));
}

TEST_CASE("Input - a key or button that goes down and up in one frame still counts as pressed")
{
    // Space, as the platform numbers it, and the left mouse button
    static constexpr uint32 Space = 44;
    static constexpr uint8 Left = 1;
    SInputSubsystem Input;
    Input.BeginFrame();
    Input.OnKeyEvent(Space, true);
    Input.OnKeyEvent(Space, false);
    Input.OnMouseButtonEvent(Left, true);
    Input.OnMouseButtonEvent(Left, false);
    CHECK(Input.WasKeyPressed(EKey::Space));
    CHECK(Input.WasMouseButtonPressed(EMouseButton::Left));

    Input.BeginFrame();
    CHECK(Input.WasKeyReleased(EKey::Space));
    CHECK_FALSE(Input.IsMouseButtonDown(EMouseButton::Left));

    // A key held for longer goes up at once
    Input.OnKeyEvent(Space, true);
    Input.BeginFrame();
    Input.OnKeyEvent(Space, false);
    CHECK(Input.WasKeyReleased(EKey::Space));
}

TEST_CASE("Input - the keys of an action name the mouse beside the keyboard, for people")
{
    SInputSubsystem Input;
    const TResult<FInputActionSet> Set = LInputActionFileLibrary::Parse(R"(
[Contexts.Play.Actions.Fire]
Bindings = [
    { Input = "Keyboard.LeftShift" },
    { Input = "Mouse.Left" },
    { Input = "Gamepad.RightTrigger" },
]
[Contexts.Play.Actions.Jump]
Bindings = [{ Input = "Gamepad.South" }]
)", "Test.input");
    REQUIRE(Set.IsOk());
    REQUIRE(Input.AddActions(Set.GetValue()).IsOk());
    CHECK(Input.GetActionKeys(Input.FindAction("Fire")) == "Left Shift / Mouse Left");

    // Without a gamepad, its inputs help nobody
    CHECK(Input.GetActionKeys(Input.FindAction("Jump")).IsEmpty());
    CHECK(FInputSource::FromGamepad(EGamepadInput::LeftStick).GetLabel() == "Left Stick");
    CHECK(FInputSource::FromKey(EKey::F1).GetLabel() == "F1");
    CHECK(FInputSource::FromKey(EKey::Num1).GetLabel() == "1");
    CHECK(FInputSource::FromKey(EKey::PageDown).GetLabel() == "Page Down");
    CHECK(FInputSource::FromKey(EKey::Numpad1).GetLabel() == "Num 1");
}

TEST_CASE("Input - every key has a place on the keyboard, and a name of its own in files and for people")
{
    // More numbers than the platform has keys
    static constexpr uint32 ScancodeCount = 512;
    TArray<FInputSource> Found;
    for (uint32 Scancode = 0; Scancode < ScancodeCount; ++Scancode)
    {
        SInputSubsystem Input;
        Input.BeginFrame();
        Input.OnKeyEvent(Scancode, true);
        if (const TOptional<FInputSource> Pressed = Input.FindPressed(true))
        {
            Found.AddUnique(*Pressed);
        }
    }
    CHECK(Found.Num() == static_cast<int32>(EKey::Count));

    TArray<FString> Labels;
    for (const FInputSource& Key : Found)
    {
        CHECK(FInputSource::FromName(Key.GetName()) == Key);
        Labels.AddUnique(Key.GetLabel());
    }
    CHECK(Labels.Num() == Found.Num());
}

TEST_CASE("Input - the keys that the platform numbers beside the letters are the ones their names say")
{
    // The numbers of the USB standard, which the platform uses
    struct FNumberedKey final
    {
        uint32 Scancode;
        FStringView Name;
    };
    static constexpr FNumberedKey Keys[] = {
        {45, "Keyboard.Minus"},
        {54, "Keyboard.Comma"},
        {76, "Keyboard.Delete"},
        {78, "Keyboard.PageDown"},
        {88, "Keyboard.NumpadEnter"},
        {89, "Keyboard.Numpad1"},
        {98, "Keyboard.Numpad0"},
        {100, "Keyboard.IntlBackslash"},
    };
    for (const FNumberedKey& Key : Keys)
    {
        SInputSubsystem Input;
        Input.BeginFrame();
        Input.OnKeyEvent(Key.Scancode, true);
        const TOptional<FInputSource> Pressed = Input.FindPressed(true);
        REQUIRE(Pressed.IsSet());
        CHECK(Pressed->GetName() == Key.Name);
    }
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

TEST_CASE("Input - the input that was pressed is found, once")
{
    // W, as the platform numbers it, and the left mouse button
    static constexpr uint32 W = 26;
    static constexpr uint8 Left = 1;
    SInputSubsystem Input;
    Input.BeginFrame();
    CHECK_FALSE(Input.FindPressed(true).IsSet());
    Input.OnKeyEvent(W, true);
    REQUIRE(Input.FindPressed(true).IsSet());
    CHECK(*Input.FindPressed(true) == FInputSource::FromKey(EKey::W));

    // A key that is still down was pressed earlier
    Input.BeginFrame();
    CHECK_FALSE(Input.FindPressed(true).IsSet());
    Input.OnMouseButtonEvent(Left, true);
    CHECK(*Input.FindPressed(true) == FInputSource::FromMouse(EMouseInput::Left));

    Input.BeginFrame();
    Input.OnMouseWheel(-1.0f);
    CHECK(*Input.FindPressed(true) == FInputSource::FromMouse(EMouseInput::Wheel));
}

TEST_CASE("A new input file is one that can be read, with a context to fill")
{
    MAssetTypeRegistry AssetTypes;
    FInputAssetTypes::Register(AssetTypes);
    const FAssetTypeDesc* const Type = AssetTypes.FindDesc(FInputAssetTypes::InputActions);
    REQUIRE(Type != nullptr);
    REQUIRE(Type->NewText.IsSet());
    const TResult<FInputActionSet> Set = LInputActionFileLibrary::Parse(*Type->NewText, "New.input");
    REQUIRE(Set.IsOk());
    CHECK(Set->Contexts.Num() == 1);
}
