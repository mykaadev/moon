#pragma once

#include "CoreMinimal.h"
#include "Input/InputDevices.h"

// The kind of value an action gives
enum class EInputValueType : uint8
{
    Bool,   // On or off, such as Jump
    Axis1D, // -1 to 1, such as Turn
    Axis2D, // A direction with a length up to 1, such as Move; X is right, Y is forward
};

// When a binding makes its action fire
enum class EInputTrigger : uint8
{
    Held,     // While the input is down
    Pressed,  // In the frame the input goes down
    Released, // In the frame the input goes up
    Hold,     // While the input is down, once it has been down for HoldSeconds
};

// The axis of a 2D action that a one-axis input drives
enum class EInputAxis : uint8
{
    X, // Right
    Y, // Forward, or up
};

// One input that drives an action, and how
struct FInputBinding final
{
    /** The input, such as Keyboard.W */
    FInputSource Source;

    /** When the binding fires */
    EInputTrigger Trigger = EInputTrigger::Held;

    /** For the Hold trigger: how long the input must be down, in seconds */
    float HoldSeconds = 0.0f;

    /** True to flip the value, such as for the key that turns the other way */
    bool bNegate = false;

    /** For a one-axis input in a 2D action: the axis it drives */
    EInputAxis Axis = EInputAxis::X;

    /** Values nearer to 0 than this count as 0, and the rest is spread over the whole range. For sticks and triggers */
    float DeadZone = 0.0f;
};

// An action as one context maps it: its type and its bindings there
struct FInputActionDesc final
{
    /** The name gameplay code finds it by, such as "Move". The same name in two contexts is the same action */
    FString Name;

    /** The kind of value */
    EInputValueType Type = EInputValueType::Bool;

    /** True to hide this action's inputs from contexts of lower priority while this context is active */
    bool bConsume = false;

    /** One line about what it does */
    FString Description;

    /** The inputs that drive it */
    TArray<FInputBinding> Bindings;
};

// A set of actions that gameplay turns on and off together, such as Flight or Menu
struct FInputContextDesc final
{
    /** The name gameplay code activates it by */
    FString Name;

    /** Contexts with a higher priority read their inputs first, and can consume them */
    int32 Priority = 0;

    /** When the context is active, for people, such as "While a run is on" */
    FString Description;

    /** The actions it maps */
    TArray<FInputActionDesc> Actions;
};

// The contexts, actions and bindings of an .input file. The file is TOML:
//
//     [Contexts.Flight]
//     Priority = 0
//     Description = "While a run is on"
//
//     [Contexts.Flight.Actions.Turn]
//     Type = "Axis1D"
//     Bindings = [
//         { Input = "Keyboard.A" },
//         { Input = "Keyboard.D", Negate = true },
//         { Input = "Gamepad.LeftStickX", Negate = true, DeadZone = 0.2 },
//     ]
//
// A binding's keys are Input, Trigger ("Held", "Pressed", "Released" or "Hold"), HoldSeconds,
// Negate, Axis ("X" or "Y") and DeadZone; only Input is needed
struct FInputActionSet final
{
public: // Functions
    /** Reads an .input file. FileName is used in error messages */
    [[nodiscard]] static TResult<FInputActionSet> Parse(FStringView Text, FStringView FileName);

    /** The name of Type as written in files, such as "Axis2D" */
    [[nodiscard]] static FStringView GetTypeName(EInputValueType Type);

    /** The name of Trigger as written in files, such as "Pressed" */
    [[nodiscard]] static FStringView GetTriggerName(EInputTrigger Trigger);

public: // Variables
    /** The contexts, sorted by name */
    TArray<FInputContextDesc> Contexts;
};
