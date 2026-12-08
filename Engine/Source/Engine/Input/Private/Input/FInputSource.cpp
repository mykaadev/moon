#include "Input/FInputSource.h"

// clang-format off
/** The names of the keys in files, in the order of EKey */
static constexpr FStringView KeyNames[] = {
    "A", "B", "C", "D", "E", "F", "G", "H", "I", "J", "K", "L", "M",
    "N", "O", "P", "Q", "R", "S", "T", "U", "V", "W", "X", "Y", "Z",
    "Num0", "Num1", "Num2", "Num3", "Num4", "Num5", "Num6", "Num7", "Num8", "Num9",
    "F1", "F2", "F3", "F4", "F5", "F6", "F7", "F8", "F9", "F10", "F11", "F12",
    "Escape", "Enter", "Space", "Tab", "Backspace",
    "Grave",
    "Left", "Right", "Up", "Down",
    "LeftShift", "RightShift", "LeftControl", "RightControl", "LeftAlt", "RightAlt",
};

/** The names of the mouse buttons in files, in the order of EMouseButton */
static constexpr FStringView MouseButtonNames[] = {"Left", "Right", "Middle", "Back", "Forward"};

/** The names of the gamepad inputs in files, in the order of EGamepadInput */
static constexpr FStringView GamepadInputNames[] = {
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

static_assert(GetArrayCount(KeyNames) == static_cast<int32>(EKey::Count),
    "Every key in EKey needs a file name, in the order of EKey.");
static_assert(GetArrayCount(MouseButtonNames) == static_cast<int32>(EMouseButton::Count),
    "Every mouse button needs a file name.");
static_assert(GetArrayCount(GamepadInputNames) == static_cast<int32>(EGamepadInput::Count),
    "Every gamepad input needs a file name.");

/** The names of the devices in files, in the order of EInputDevice */
static constexpr FStringView DeviceNames[] = {"Keyboard", "Mouse", "Gamepad"};

/** The input names of each device, in the order of EInputDevice */
static constexpr TArrayView<const FStringView> DeviceInputNames[] = {KeyNames, MouseButtonNames, GamepadInputNames};

static_assert(GetArrayCount(DeviceNames) == static_cast<int32>(EInputDevice::Count), "Every device needs a file name.");
static_assert(GetArrayCount(DeviceInputNames) == static_cast<int32>(EInputDevice::Count), "Every device needs input names.");

bool FInputSource::IsValid() const
{
    return Code < DeviceInputNames[static_cast<int32>(Device)].Num();
}

bool FInputSource::Is2D() const
{
    return Device == EInputDevice::Gamepad
        && (Code == static_cast<uint8>(EGamepadInput::LeftStick) || Code == static_cast<uint8>(EGamepadInput::RightStick));
}

bool FInputSource::IsAnalog() const
{
    return Device == EInputDevice::Gamepad && Code >= static_cast<uint8>(EGamepadInput::LeftStickX);
}

FStringView FInputSource::GetInputName() const
{
    const TArrayView<const FStringView> Inputs = DeviceInputNames[static_cast<int32>(Device)];
    return Code < Inputs.Num() ? Inputs[Code] : FStringView("Unknown");
}

FString FInputSource::GetName() const
{
    return FString::Format("{}.{}", DeviceNames[static_cast<int32>(Device)], GetInputName());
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
    const int32 Device = FindName(DeviceNames, DeviceName);
    const int32 Index = Device == IndexNone ? IndexNone : FindName(DeviceInputNames[Device], InputName);
    if (Index == IndexNone)
    {
        return {};
    }
    return FInputSource{static_cast<EInputDevice>(Device), static_cast<uint8>(Index)};
}

int32 FInputSource::FindName(TArrayView<const FStringView> Names, FStringView Name)
{
    for (int32 Index = 0; Index < Names.Num(); ++Index)
    {
        if (Names[Index].Equals(Name, ECaseSensitivity::Insensitive))
        {
            return Index;
        }
    }
    return IndexNone;
}
