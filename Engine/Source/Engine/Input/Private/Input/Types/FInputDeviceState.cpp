#include "Input/Types/FInputDeviceState.h"

FVector2 FInputDeviceState::Read(FInputSource Source) const
{
    switch (Source.Device)
    {
    case EInputDevice::Keyboard:
        return FVector2(Source.Code < KeyCount && Keys[Source.Code] ? 1.0f : 0.0f, 0.0f);
    case EInputDevice::Mouse:
        switch (static_cast<EMouseInput>(Source.Code))
        {
        case EMouseInput::MotionX: return FVector2(MouseMotion.X, 0.0f);
        case EMouseInput::MotionY: return FVector2(MouseMotion.Y, 0.0f);
        case EMouseInput::Wheel:   return FVector2(MouseWheel, 0.0f);
        case EMouseInput::Motion:  return MouseMotion;
        default:                   break;
        }
        return FVector2(Source.Code < MouseButtonCount && MouseButtons[Source.Code] ? 1.0f : 0.0f, 0.0f);
    case EInputDevice::Touch:
        switch (static_cast<ETouchInput>(Source.Code))
        {
        case ETouchInput::DragX: return FVector2(TouchDrag.X, 0.0f);
        case ETouchInput::DragY: return FVector2(TouchDrag.Y, 0.0f);
        case ETouchInput::Drag:  return TouchDrag;
        default:                 break;
        }
        return FVector2(Source.Code < TouchCount && Touches[Source.Code] ? 1.0f : 0.0f, 0.0f);
    case EInputDevice::Gamepad:
    case EInputDevice::Count:
        break;
    }

    const int32 FirstAxis = static_cast<int32>(EGamepadInput::LeftStickX);
    if (Source.Code < GamepadButtonCount)
    {
        return FVector2(GamepadButtons[Source.Code] ? 1.0f : 0.0f, 0.0f);
    }
    if (Source.Code < static_cast<int32>(EGamepadInput::LeftStick))
    {
        return FVector2(GamepadAxes[Source.Code - FirstAxis], 0.0f);
    }
    const bool bLeft = Source.Code == static_cast<uint8>(EGamepadInput::LeftStick);
    const int32 XAxis = static_cast<int32>(bLeft ? EGamepadInput::LeftStickX : EGamepadInput::RightStickX) - FirstAxis;
    return FVector2(GamepadAxes[XAxis], GamepadAxes[XAxis + 1]);
}
