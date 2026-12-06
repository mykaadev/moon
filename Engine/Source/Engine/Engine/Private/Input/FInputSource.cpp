#include "Input/InputTypes.h"
#include "Input/FInputSource.h"
#include "Input/Data/FInputDeviceState.h"

#include <iterator>

// The names of inputs in files, in the order of their enums
class FInputSourceNames final
{
public: // Functions
    FInputSourceNames() = delete;

    /** The names of the keys, in the order of EKey */
    [[nodiscard]] static TArrayView<const FStringView> GetKeys()
    {
        // clang-format off
        static constexpr FStringView Names[] = {
            "A", "B", "C", "D", "E", "F", "G", "H", "I", "J", "K", "L", "M",
            "N", "O", "P", "Q", "R", "S", "T", "U", "V", "W", "X", "Y", "Z",
            "Num0", "Num1", "Num2", "Num3", "Num4", "Num5", "Num6", "Num7", "Num8", "Num9",
            "F1", "F2", "F3", "F4", "F5", "F6", "F7", "F8", "F9", "F10", "F11", "F12",
            "Escape", "Enter", "Space", "Tab", "Backspace",
            "Grave",
            "Left", "Right", "Up", "Down",
            "LeftShift", "RightShift", "LeftControl", "RightControl", "LeftAlt", "RightAlt",
        };
        // clang-format on
        static_assert(std::size(Names) == static_cast<std::size_t>(EKey::Count), "Every key in EKey needs a file name, in the order of EKey.");
        return Names;
    }

    /** The names of the mouse buttons, in the order of EMouseButton */
    [[nodiscard]] static TArrayView<const FStringView> GetMouseButtons()
    {
        static constexpr FStringView Names[] = {"Left", "Right", "Middle", "Back", "Forward"};
        static_assert(std::size(Names) == static_cast<std::size_t>(EMouseButton::Count), "Every mouse button needs a file name.");
        return Names;
    }

    /** The names of the gamepad inputs, in the order of EGamepadInput */
    [[nodiscard]] static TArrayView<const FStringView> GetGamepadInputs()
    {
        // clang-format off
        static constexpr FStringView Names[] = {
            "South", "East", "West", "North",
            "Back", "Guide", "Start",
            "LeftStickButton", "RightStickButton",
            "LeftShoulder", "RightShoulder",
            "DPadUp", "DPadDown", "DPadLeft", "DPadRight",
            "LeftStickX", "LeftStickY", "RightStickX", "RightStickY",
            "LeftTrigger", "RightTrigger",
            "LeftStick", "RightStick",
        };
        // clang-format on
        static_assert(std::size(Names) == static_cast<std::size_t>(EGamepadInput::Count), "Every gamepad input needs a file name.");
        return Names;
    }

    /** The names of the device, such as "Keyboard" */
    [[nodiscard]] static FStringView GetDevice(EInputDevice Device)
    {
        switch (Device)
        {
        case EInputDevice::Keyboard: return "Keyboard";
        case EInputDevice::Mouse:    return "Mouse";
        case EInputDevice::Gamepad:  return "Gamepad";
        }
        return "Keyboard";
    }

    /** The input names of Device */
    [[nodiscard]] static TArrayView<const FStringView> GetInputs(EInputDevice Device)
    {
        switch (Device)
        {
        case EInputDevice::Keyboard: return GetKeys();
        case EInputDevice::Mouse:    return GetMouseButtons();
        case EInputDevice::Gamepad:  return GetGamepadInputs();
        }
        return GetKeys();
    }
};

bool FInputSource::Is2D() const
{
    return Device == EInputDevice::Gamepad && (Code == static_cast<uint8>(EGamepadInput::LeftStick) || Code == static_cast<uint8>(EGamepadInput::RightStick));
}

bool FInputSource::IsAnalog() const
{
    return Device == EInputDevice::Gamepad && Code >= static_cast<uint8>(EGamepadInput::LeftStickX);
}

FString FInputSource::GetName() const
{
    const TArrayView<const FStringView> Inputs = FInputSourceNames::GetInputs(Device);
    const FStringView Input = Code < Inputs.Num() ? Inputs[Code] : FStringView("Unknown");
    return FString::Format("{}.{}", FInputSourceNames::GetDevice(Device), Input);
}

TOptional<FInputSource> FInputSource::FromName(FStringView Name)
{
    const int32 Dot = Name.Find(".");
    if (Dot == IndexNone)
    {
        return {};
    }
    const FStringView DeviceName = Name.Left(Dot);
    const FStringView InputName = Name.RightChop(Dot + 1);
    for (const EInputDevice Device : {EInputDevice::Keyboard, EInputDevice::Mouse, EInputDevice::Gamepad})
    {
        if (!DeviceName.Equals(FInputSourceNames::GetDevice(Device), ECaseSensitivity::Insensitive))
        {
            continue;
        }
        const TArrayView<const FStringView> Inputs = FInputSourceNames::GetInputs(Device);
        for (int32 Index = 0; Index < Inputs.Num(); ++Index)
        {
            if (InputName.Equals(Inputs[Index], ECaseSensitivity::Insensitive))
            {
                return FInputSource{Device, static_cast<uint8>(Index)};
            }
        }
    }
    return {};
}

FVector2 FInputDeviceState::Read(FInputSource Source) const
{
    switch (Source.Device)
    {
    case EInputDevice::Keyboard:
        return {Source.Code < KeyCount && Keys[Source.Code] ? 1.0f : 0.0f, 0.0f};
    case EInputDevice::Mouse:
        return {Source.Code < MouseButtonCount && MouseButtons[Source.Code] ? 1.0f : 0.0f, 0.0f};
    case EInputDevice::Gamepad:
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
