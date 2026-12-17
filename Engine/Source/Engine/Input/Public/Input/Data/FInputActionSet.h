#pragma once

#include "CoreMinimal.h"
#include "Input/FInputSource.h"
#include "Input/InputTypes.h"

// One input that drives an action, and how
struct FInputBinding final
{
    /** The input, such as Keyboard.W */
    MPROPERTY(EditAnywhere, Tooltip("Such as Keyboard.W, Mouse.Left, Mouse.Wheel or Gamepad.LeftStick"))
    FInputSource Input;

    /** When the binding fires */
    MPROPERTY(EditAnywhere, Tooltip("Held fires while the input is down, Pressed in the frame it goes down, Released in the frame it goes up, and Hold once it was down for a while"))
    EInputTrigger Trigger = EInputTrigger::Held;

    /** For the Hold trigger: how long the input must be down, in seconds */
    MPROPERTY(EditAnywhere, ClampMin(0.0f), Units("s"), EditCondition("Trigger == Hold"), Tooltip("How long the input must be down"))
    float HoldSeconds = 0.0f;

    /** True to flip the value, such as for the key that turns the other way */
    MPROPERTY(EditAnywhere, DisplayName("Reverse"), Redirect("Negate"),
        Tooltip("Turns the value around: left instead of right, down instead of up"))
    bool bNegate = false;

    /** For a one-axis input in a 2D action: the axis it drives */
    MPROPERTY(EditAnywhere, Tooltip("What a key drives in an action with two axes: X is right, Y is forward or up"))
    EInputAxis Axis = EInputAxis::X;

    /** Values nearer to 0 than this count as 0, and the rest is spread over the whole range. For sticks and triggers */
    MPROPERTY(EditAnywhere, ClampMin(0.0f), ClampMax(0.95f),
        Tooltip("For sticks and triggers: how far they move before they count"))
    float DeadZone = 0.0f;

    /** Multiplies the value. For a Delta action, such as how many degrees to turn: how much one pixel or notch of the
     *  mouse counts, or one second of a key or a full stick */
    MPROPERTY(EditAnywhere, ClampMin(0.001f), Tooltip("Multiplies the value, such as how fast the mouse turns the camera"))
    float Scale = 1.0f;
};

// An action as one context maps it: its type and its bindings there
struct FInputActionDesc final
{
    /** The name gameplay code finds it by, such as "Move". The same name in two contexts is the same action */
    FString Name;

    /** The type of value */
    MPROPERTY(EditAnywhere, Tooltip("Bool is on or off, such as a jump. Axis is from -1 to 1, or a direction. Delta is how much to change by, such as a camera the mouse turns"))
    EInputValueType Type = EInputValueType::Bool;

    /** True to hide this action's inputs from contexts of lower priority while this context is active */
    MPROPERTY(EditAnywhere, DisplayName("Consume Input"), Redirect("Consume"),
        Tooltip("Contexts of lower priority do not get these inputs while this one is on"))
    bool bConsume = false;

    /** One line about what it does */
    MPROPERTY(EditAnywhere, Tooltip("One line about what it does"))
    FString Description;

    /** The inputs that drive it */
    MPROPERTY()
    TArray<FInputBinding> Bindings;
};

// A set of actions that gameplay turns on and off together, such as Flight or Menu
struct FInputContextDesc final
{
    /** The name gameplay code activates it by */
    FString Name;

    /** Contexts with a higher priority read their inputs first, and can consume them */
    MPROPERTY(EditAnywhere, Tooltip("The context with the highest number reads its inputs first"))
    int32 Priority = 0;

    /** When the context is active, for people, such as "While a run is on" */
    MPROPERTY(EditAnywhere, DisplayName("Active When"),
        Tooltip("One line for people, such as: While the player is in control. The game turns the context on"))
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
//         { Input = "Keyboard.D", bNegate = true },
//         { Input = "Gamepad.LeftStickX", bNegate = true, DeadZone = 0.2 },
//     ]
//
// A context's and an action's name is its table's; the other keys are the fields below. Only a
// binding's Input is needed
struct FInputActionSet final
{
public: // Variables
    /** The contexts, sorted by name */
    TArray<FInputContextDesc> Contexts;
};
