#pragma once

#include "CoreMinimal.h"
#include "Input/FInputSource.h"
#include "Input/InputTypes.h"

// One input that drives an action, and how
struct FInputBinding final
{
    /** The input, such as Keyboard.W */
    MPROPERTY()
    FInputSource Input;

    /** When the binding fires */
    MPROPERTY()
    EInputTrigger Trigger = EInputTrigger::Held;

    /** For the Hold trigger: how long the input must be down, in seconds */
    MPROPERTY(Units("s"))
    float HoldSeconds = 0.0f;

    /** True to flip the value, such as for the key that turns the other way */
    MPROPERTY(Redirect("Negate"))
    bool bNegate = false;

    /** For a one-axis input in a 2D action: the axis it drives */
    MPROPERTY()
    EInputAxis Axis = EInputAxis::X;

    /** Values nearer to 0 than this count as 0, and the rest is spread over the whole range. For sticks and triggers */
    MPROPERTY()
    float DeadZone = 0.0f;

    /** Multiplies the value. For a Delta action, such as how many degrees to turn: how much one pixel or notch of the
     *  mouse counts, or one second of a key or a full stick */
    MPROPERTY()
    float Scale = 1.0f;
};

// An action as one context maps it: its type and its bindings there
struct FInputActionDesc final
{
    /** The name gameplay code finds it by, such as "Move". The same name in two contexts is the same action */
    FString Name;

    /** The type of value */
    MPROPERTY()
    EInputValueType Type = EInputValueType::Bool;

    /** True to hide this action's inputs from contexts of lower priority while this context is active */
    MPROPERTY(Redirect("Consume"))
    bool bConsume = false;

    /** One line about what it does */
    MPROPERTY()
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
    MPROPERTY()
    int32 Priority = 0;

    /** When the context is active, for people, such as "While a run is on" */
    MPROPERTY()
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
