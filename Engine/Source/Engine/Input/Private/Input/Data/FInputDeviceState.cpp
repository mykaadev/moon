#include "Input/Data/FInputDeviceState.h"

FVector2 FInputDeviceState::Read(FInputSource Source) const
{
    switch (Source.Device)
    {
    case EInputDevice::Keyboard:
        return {Source.Code < KeyCount && Keys[Source.Code] ? 1.0f : 0.0f, 0.0f};
    case EInputDevice::Mouse:
        switch (static_cast<EMouseInput>(Source.Code))
        {
        case EMouseInput::MotionX: return {MouseMotion.X, 0.0f};
        case EMouseInput::MotionY: return {MouseMotion.Y, 0.0f};
        case EMouseInput::Wheel:   return {MouseWheel, 0.0f};
        case EMouseInput::Motion:  return MouseMotion;
        default:                   break;
        }
        return {Source.Code < MouseButtonCount && MouseButtons[Source.Code] ? 1.0f : 0.0f, 0.0f};
    case EInputDevice::Gamepad:
    case EInputDevice::Count:
        break;
    }

    const int32 FirstAxis = static_cast<int32>(EGamepadInput::LeftStickX);
    if (Source.Code < GamepadButtonCount)
    {
        return {GamepadButtons[Source.Code] ? 1.0f : 0.0f, 0.0f};
    }
    if (Source.Code < static_cast<int32>(EGamepadInput::LeftStick))
    {
        return {GamepadAxes[Source.Code - FirstAxis], 0.0f};
    }
    const bool bLeft = Source.Code == static_cast<uint8>(EGamepadInput::LeftStick);
    const int32 XAxis = static_cast<int32>(bLeft ? EGamepadInput::LeftStickX : EGamepadInput::RightStickX) - FirstAxis;
    return {GamepadAxes[XAxis], GamepadAxes[XAxis + 1]};
}
