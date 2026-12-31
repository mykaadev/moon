#pragma once

#include "Core/CoreMinimal.h"
#include "Input/Types/FInputSource.h"

// The state of every input device in one frame, filled from platform events
struct FInputDeviceState final
{
public: // Functions
    /** The value of Source: 1 or 0, -1 to 1, 0 to 1, or X and Y, by kind of input */
    [[nodiscard]] FVector2 Read(FInputSource Source) const;

public: // Variables
    /** The number of keys */
    static constexpr int32 KeyCount = static_cast<int32>(EKey::Count);

    /** The number of mouse buttons */
    static constexpr int32 MouseButtonCount = static_cast<int32>(EMouseButton::Count);

    /** The number of gamepad buttons */
    static constexpr int32 GamepadButtonCount = static_cast<int32>(EGamepadInput::LeftStickX);

    /** The number of gamepad axes */
    static constexpr int32 GamepadAxisCount =
        static_cast<int32>(EGamepadInput::LeftStick) - static_cast<int32>(EGamepadInput::LeftStickX);

    /** True for each key that is down */
    TStaticArray<bool, KeyCount> Keys;

    /** True for each mouse button that is down */
    TStaticArray<bool, MouseButtonCount> MouseButtons;

    /** How far the mouse moved in this frame while the game holds it */
    FVector2 MouseMotion;

    /** How far the wheel turned away from the user in this frame, in notches */
    float MouseWheel = 0.0f;

    /** True for each gamepad button that is down */
    TStaticArray<bool, GamepadButtonCount> GamepadButtons;

    /** The number of touch inputs that are on or off */
    static constexpr int32 TouchCount = static_cast<int32>(ETouchInput::DragX);

    /** True for each touch input that is on */
    TStaticArray<bool, TouchCount> Touches;

    /** How far the finger that drags moved in this frame, X right and Y up, in heights of the picture */
    FVector2 TouchDrag;

    /** The value of each gamepad axis, in EGamepadInput order: sticks -1 to 1, triggers 0 to 1 */
    TStaticArray<float, GamepadAxisCount> GamepadAxes;
};
