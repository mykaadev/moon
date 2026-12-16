#pragma once

#include "CoreMinimal.h"

// Physical keys, named after the US keyboard layout. EKey::W is the key in the W
// position on every layout, so WASD controls also work on AZERTY keyboards
// clang-format off
enum class EKey : uint8
{
    A, B, C, D, E, F, G, H, I, J, K, L, M,
    N, O, P, Q, R, S, T, U, V, W, X, Y, Z,

    Num0, Num1, Num2, Num3, Num4, Num5, Num6, Num7, Num8, Num9,

    F1, F2, F3, F4, F5, F6, F7, F8, F9, F10, F11, F12,

    Escape, Enter, Space, Tab, Backspace,
    Grave, // The key left of 1 on a US keyboard, which opens the console

    Left, Right, Up, Down,

    LeftShift, RightShift, LeftControl, RightControl, LeftAlt, RightAlt,

    Count, // The number of keys; not a key
};
// clang-format on

// The buttons of a mouse
enum class EMouseButton : uint8
{
    Left,
    Right,
    Middle,
    Back,    // The side button nearer the user
    Forward, // The side button farther from the user

    Count, // The number of buttons; not a button
};

// The inputs of a mouse: its buttons, then how it moved and how its wheel turned in this frame
enum class EMouseInput : uint8
{
    Left = static_cast<uint8>(EMouseButton::Left),
    Right = static_cast<uint8>(EMouseButton::Right),
    Middle = static_cast<uint8>(EMouseButton::Middle),
    Back = static_cast<uint8>(EMouseButton::Back),
    Forward = static_cast<uint8>(EMouseButton::Forward),

    MotionX = static_cast<uint8>(EMouseButton::Count), // How far it moved right, in window pixels, while the game holds it
    MotionY, // How far it moved up, in window pixels, while the game holds it
    Wheel,   // How far the wheel turned away from the user, in notches

    Motion, // Both axes of the motion at once

    Count, // The number of inputs; not an input
};

// The inputs of a gamepad, named by position, so South is A on an Xbox pad and Cross on a
// PlayStation pad. Buttons come first, then the axes, then the two sticks as 2D inputs
// clang-format off
enum class EGamepadInput : uint8
{
    South, East, West, North,
    Back, Guide, Start,
    LeftStickButton, RightStickButton,
    LeftShoulder, RightShoulder,
    DPadUp, DPadDown, DPadLeft, DPadRight,

    LeftStickX, LeftStickY, RightStickX, RightStickY, // -1 to 1; up and right are positive
    LeftTrigger, RightTrigger,                        // 0 to 1

    LeftStick, RightStick, // Both axes of a stick at once

    Count, // The number of inputs; not an input
};
// clang-format on

// The type of device an input comes from
enum class EInputDevice : uint8
{
    Keyboard,
    Mouse,
    Gamepad,
    Count, // The number of devices; not a device
};

// The type of value an action gives
enum class EInputValueType : uint8
{
    Bool,   // On or off, such as Jump
    Axis1D, // -1 to 1, such as Turn
    Axis2D, // A direction with a length up to 1, such as Move; X is right, Y is forward

    // How much to change by in this frame, with no limit, such as Zoom. What the mouse did counts as
    // it is; a held key or stick counts for each second it is held
    Delta1D,
    Delta2D, // The same with two axes, such as Look; X is right, Y is up

    Count, // The number of types; not a type
};

// When a binding makes its action fire
enum class EInputTrigger : uint8
{
    Held,     // While the input is down
    Pressed,  // In the frame the input goes down
    Released, // In the frame the input goes up
    Hold,     // While the input is down, once it has been down for HoldSeconds
    Count,    // The number of triggers; not a trigger
};

// The axis of a 2D action that a one-axis input drives
enum class EInputAxis : uint8
{
    X, // Right
    Y, // Forward, or up
};

// Refers to an action, for reading it each frame without looking up its name
struct FInputActionId final
{
public: // Functions
    /** True when the id refers to an action */
    [[nodiscard]] bool IsValid() const { return Index != IndexNone; }

    /** Equal when both refer to the same action */
    [[nodiscard]] bool operator==(const FInputActionId& Other) const = default;

public: // Variables
    /** The action's place in the input actions, or IndexNone */
    int32 Index = IndexNone;
};

// The state of a context, for tools
struct FInputContextInfo final
{
    /** The name */
    FString Name;

    /** Its priority */
    int32 Priority = 0;

    /** When it is active, for people */
    FString Description;

    /** True while it is active */
    bool bActive = false;
};

// The state of an action in this frame, for tools
struct FInputActionInfo final
{
    /** The name */
    FString Name;

    /** The type of value */
    EInputValueType Type = EInputValueType::Bool;

    /** The value: X for a one-axis action, 1 or 0 for a bool */
    FVector2 Value;

    /** True while the action fires */
    bool bActive = false;

    /** True while a context that maps the action is active, so the action can fire */
    bool bInActiveContext = false;

    /** Its bindings, as "Context: Input (Trigger)", for people */
    TArray<FString> Bindings;
};

// What happened to an action
enum class EInputActionChange : uint8
{
    Started, // The action began to fire
    Ended,   // The action stopped firing
    Blocked, // A context of higher priority consumed an input that would fire it
};

// Something that happened to an action in this frame, for tools
struct FInputActionEvent final
{
    /** The action */
    FString Action;

    /** What happened */
    EInputActionChange Change = EInputActionChange::Started;

    /** The input that started the action or was consumed, such as "Keyboard.W"; empty when the action ended */
    FString Input{};

    /** The context that consumed the input, when the change is Blocked */
    FString BlockedBy{};
};
