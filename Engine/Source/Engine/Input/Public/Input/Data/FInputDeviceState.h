#pragma once

#include "CoreMinimal.h"
#include "Input/FInputSource.h"

// The state of every input device in one frame. The input system fills it from platform
// events; tests fill it by hand
struct FInputDeviceState final
{
public: // Functions
    /** The value of Source: 1 or 0 for a key or button, -1 to 1 for a stick axis, 0 to 1 for a trigger, and X and Y for
     *  a stick */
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

    /** True for each gamepad button that is down */
    TStaticArray<bool, GamepadButtonCount> GamepadButtons;

    /** The value of each gamepad axis, in the order of EGamepadInput: sticks -1 to 1 with up and right positive,
     *  triggers 0 to 1 */
    TStaticArray<float, GamepadAxisCount> GamepadAxes;
};
