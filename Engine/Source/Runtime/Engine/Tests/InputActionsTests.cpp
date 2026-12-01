#include "Input/MInputActions.h"
#include "Input/Library/FInputActionFile.h"
#include "Input/FInputSource.h"
#include "Input/Data/FInputDeviceState.h"

#include <doctest/doctest.h>

// Flight and Menu contexts like a small game's, with every kind of binding
static constexpr const char* TestActions = R"(
[Contexts.Flight]
Priority = 0
Description = "While playing"

[Contexts.Flight.Actions.Move]
Type = "Axis2D"
Bindings = [
    { Input = "Keyboard.W", Axis = "Y" },
    { Input = "Keyboard.S", Axis = "Y", Negate = true },
    { Input = "Keyboard.D" },
    { Input = "Keyboard.A", Negate = true },
    { Input = "Gamepad.LeftStick", DeadZone = 0.2 },
]

[Contexts.Flight.Actions.Turn]
Type = "Axis1D"
Bindings = [{ Input = "Gamepad.LeftStickX", DeadZone = 0.2 }]

[Contexts.Flight.Actions.Dash]
Bindings = [{ Input = "Keyboard.Space", Trigger = "Pressed" }, { Input = "Gamepad.South", Trigger = "Pressed" }]

[Contexts.Flight.Actions.Drill]
Bindings = [{ Input = "Mouse.Left" }, { Input = "Keyboard.F", Trigger = "Hold", HoldSeconds = 0.2 }]

[Contexts.Menu]
Priority = 10

[Contexts.Menu.Actions.Confirm]
Consume = true
Bindings = [{ Input = "Keyboard.Space", Trigger = "Pressed" }]
)";

// Input actions with the test file added
static void AddTestActions(MInputActions& Actions)
{
    const TResult<FInputActionSet> Set = FInputActionFile::Parse(TestActions, "Test.input");
    REQUIRE(Set.IsOk());
    REQUIRE(Actions.AddSet(Set.GetValue()).IsOk());
}

// Moves the devices one frame on: what was current becomes previous
static void Step(MInputActions& Actions, FInputDeviceState& Current, FInputDeviceState& Previous, float DeltaTime = 1.0f / 60.0f)
{
    Actions.Update(Current, Previous, DeltaTime);
    Previous = Current;
}

TEST_CASE("An .input file reads into contexts, actions and bindings")
{
    const TResult<FInputActionSet> Set = FInputActionFile::Parse(TestActions, "Test.input");
    REQUIRE(Set.IsOk());
    REQUIRE(Set->Contexts.Num() == 2);
    const FInputContextDesc& Flight = Set->Contexts[0];
    CHECK(Flight.Name == "Flight");
    CHECK(Flight.Description == "While playing");
    CHECK(Set->Contexts[1].Priority == 10);

    const FInputActionDesc* const Drill = Flight.Actions.FindByPredicate([](const FInputActionDesc& Action)
    {
        return Action.Name == "Drill";
    });
    REQUIRE(Drill != nullptr);
    CHECK(Drill->Type == EInputValueType::Bool);
    REQUIRE(Drill->Bindings.Num() == 2);
    CHECK(Drill->Bindings[0].Source == FInputSource::FromMouse(EMouseButton::Left));
    CHECK(Drill->Bindings[1].Trigger == EInputTrigger::Hold);
    CHECK(Drill->Bindings[1].HoldSeconds == doctest::Approx(0.2f));
    CHECK(FInputSource::FromGamepad(EGamepadInput::LeftStick).GetName() == "Gamepad.LeftStick");
}

TEST_CASE("Mistakes in an .input file are refused with where they are")
{
    CHECK(FInputActionFile::Parse("[Contexts.A.Actions.B]\nBindings = [{ Input = \"Keyboard.Q2\" }]\n", "Bad.input").GetError().Message.Contains("Keyboard.Q2"));
    CHECK(FInputActionFile::Parse("[Contexts.A.Actions.B]\nBindings = [{ Input = \"Keyboard.Q\", Negage = true }]\n", "Bad.input").GetError().Message.Contains("Negage"));
    CHECK(FInputActionFile::Parse("[Contexts.A.Actions.B]\nType = \"Axis1D\"\nBindings = [{ Input = \"Gamepad.LeftStick\" }]\n", "Bad.input").GetError().Message.Contains("two axes"));
    CHECK(FInputActionFile::Parse("[Contexts.A.Actions.B]\nBindings = [{ Input = \"Keyboard.Q\", Trigger = \"Hold\" }]\n", "Bad.input").GetError().Message.Contains("HoldSeconds"));
    CHECK(FInputActionFile::Parse("[Contexts.A.Actions.B]\nType = \"Axis1D\"\n[Contexts.C.Actions.B]\nType = \"Bool\"\n", "Bad.input").GetError().Message.Contains("one type"));
    CHECK(FInputActionFile::Parse("Name = 1\n", "Empty.input").GetError().Message.Contains("no contexts"));
}

TEST_CASE("Keys drive a 2D action on their axes, and a stick past its dead zone reaches full length")
{
    MInputActions Actions;
    AddTestActions(Actions);
    REQUIRE(Actions.ActivateContext("Flight"));
    const FInputActionId Move = Actions.FindAction("move");
    REQUIRE(Move.IsValid());

    FInputDeviceState Current;
    FInputDeviceState Previous;
    Current.Keys[static_cast<int32>(EKey::W)] = true;
    Current.Keys[static_cast<int32>(EKey::D)] = true;
    Step(Actions, Current, Previous);
    CHECK(Actions.IsActive(Move));
    CHECK(Actions.WasPressed(Move));
    CHECK(Actions.GetAxis2D(Move).Length() == doctest::Approx(1.0f));
    CHECK(Actions.GetAxis2D(Move).X == doctest::Approx(Actions.GetAxis2D(Move).Y));

    Current.Keys.Fill(false);
    Current.GamepadAxes[static_cast<int32>(EGamepadInput::LeftStickY) - static_cast<int32>(EGamepadInput::LeftStickX)] = 0.1f;
    Step(Actions, Current, Previous);
    CHECK_FALSE(Actions.IsActive(Move));
    CHECK(Actions.WasReleased(Move));

    Current.GamepadAxes[static_cast<int32>(EGamepadInput::LeftStickY) - static_cast<int32>(EGamepadInput::LeftStickX)] = 0.6f;
    Step(Actions, Current, Previous);
    CHECK(Actions.GetAxis2D(Move).Y == doctest::Approx(0.5f));
}

TEST_CASE("Pressed fires once, Hold fires after its time, and inactive contexts read nothing")
{
    MInputActions Actions;
    AddTestActions(Actions);
    const FInputActionId Dash = Actions.FindAction("Dash");
    const FInputActionId Drill = Actions.FindAction("Drill");

    FInputDeviceState Current;
    FInputDeviceState Previous;
    Current.Keys[static_cast<int32>(EKey::Space)] = true;
    Step(Actions, Current, Previous);
    CHECK_FALSE(Actions.IsActive(Dash));

    Actions.ActivateContext("Flight");
    Current.Keys[static_cast<int32>(EKey::Space)] = false;
    Step(Actions, Current, Previous);
    Current.Keys[static_cast<int32>(EKey::Space)] = true;
    Step(Actions, Current, Previous);
    CHECK(Actions.WasPressed(Dash));
    Step(Actions, Current, Previous);
    CHECK_FALSE(Actions.IsActive(Dash));

    Current.Keys[static_cast<int32>(EKey::F)] = true;
    Step(Actions, Current, Previous, 0.1f);
    CHECK_FALSE(Actions.IsActive(Drill));
    Step(Actions, Current, Previous, 0.15f);
    CHECK(Actions.IsActive(Drill));
}

TEST_CASE("A context of higher priority consumes the inputs of its consuming actions")
{
    MInputActions Actions;
    AddTestActions(Actions);
    const FInputActionId Dash = Actions.FindAction("Dash");
    const FInputActionId Confirm = Actions.FindAction("Confirm");
    Actions.ActivateContext("Flight");
    Actions.ActivateContext("Menu");

    FInputDeviceState Current;
    FInputDeviceState Previous;
    Current.Keys[static_cast<int32>(EKey::Space)] = true;
    Step(Actions, Current, Previous);
    CHECK(Actions.WasPressed(Confirm));
    CHECK_FALSE(Actions.IsActive(Dash));
    CHECK(Actions.GetEvents().ContainsByPredicate([](const FInputActionEvent& Event)
    {
        return Event.Change == EInputActionChange::Blocked && Event.Input == "Keyboard.Space" && Event.BlockedBy == "Menu";
    }));

    // The gamepad's South button is not Menu's, so Dash still sees it
    Current.GamepadButtons[static_cast<int32>(EGamepadInput::South)] = true;
    Step(Actions, Current, Previous);
    CHECK(Actions.WasPressed(Dash));

    TArray<FInputContextInfo> Contexts = Actions.GetContexts();
    REQUIRE(Contexts.Num() == 2);
    CHECK(Contexts[0].Name == "Menu");
}
