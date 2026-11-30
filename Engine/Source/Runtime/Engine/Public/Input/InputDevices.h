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

// The kind of device an input comes from
enum class EInputDevice : uint8
{
    Keyboard,
    Mouse,
    Gamepad,
};

// One input of one device, such as the W key or the left stick of the gamepad. Written in
// files as "Device.Input": "Keyboard.W", "Mouse.Left", "Gamepad.LeftStick"
struct FInputSource final
{
public: // Functions
    /** A key */
    static constexpr FInputSource FromKey(EKey Key) { return {EInputDevice::Keyboard, static_cast<uint8>(Key)}; }

    /** A mouse button */
    static constexpr FInputSource FromMouse(EMouseButton Button) { return {EInputDevice::Mouse, static_cast<uint8>(Button)}; }

    /** A gamepad input */
    static constexpr FInputSource FromGamepad(EGamepadInput Input) { return {EInputDevice::Gamepad, static_cast<uint8>(Input)}; }

    /** True for an input with two axes, a gamepad stick */
    [[nodiscard]] bool Is2D() const;

    /** True for an input that gives values between its ends, such as a stick or a trigger, rather than only down or up */
    [[nodiscard]] bool IsAnalog() const;

    /** The name as written in files, such as "Keyboard.W" */
    [[nodiscard]] FString GetName() const;

    /** The input with the name Name, compared without regard to case. Empty for an unknown name */
    [[nodiscard]] static TOptional<FInputSource> FromName(FStringView Name);

    /** Equal when the device and the input are */
    [[nodiscard]] constexpr bool operator==(const FInputSource& Other) const = default;

public: // Variables
    /** The device */
    EInputDevice Device = EInputDevice::Keyboard;

    /** The input on the device: an EKey, an EMouseButton or an EGamepadInput */
    uint8 Code = 0;
};

// The state of every input device in one frame. The input system fills it from platform
// events; tests fill it by hand
struct FInputDeviceState final
{
public: // Functions
    /** The value of Source: 1 or 0 for a key or button, -1 to 1 for a stick axis, 0 to 1 for a trigger, and X and Y for a stick */
    [[nodiscard]] FVector2 Read(FInputSource Source) const;

public: // Variables
    /** The number of keys */
    static constexpr int32 KeyCount = static_cast<int32>(EKey::Count);

    /** The number of mouse buttons */
    static constexpr int32 MouseButtonCount = static_cast<int32>(EMouseButton::Count);

    /** The number of gamepad buttons */
    static constexpr int32 GamepadButtonCount = static_cast<int32>(EGamepadInput::LeftStickX);

    /** The number of gamepad axes */
    static constexpr int32 GamepadAxisCount = static_cast<int32>(EGamepadInput::LeftStick) - static_cast<int32>(EGamepadInput::LeftStickX);

    /** True for each key that is down */
    TStaticArray<bool, KeyCount> Keys;

    /** True for each mouse button that is down */
    TStaticArray<bool, MouseButtonCount> MouseButtons;

    /** True for each gamepad button that is down */
    TStaticArray<bool, GamepadButtonCount> GamepadButtons;

    /** The value of each gamepad axis, in the order of EGamepadInput: sticks -1 to 1 with up and right positive, triggers 0 to 1 */
    TStaticArray<float, GamepadAxisCount> GamepadAxes;
};
