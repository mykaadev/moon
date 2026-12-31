#include "Input/Types/FInputSource.h"

#include "Core/Reflection/Libraries/LReflectionLibrary.h"
#include "Input/Subsystems/SInputSubsystem.h"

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
    "Minus", "Equals", "LeftBracket", "RightBracket", "Backslash",
    "Semicolon", "Apostrophe", "Comma", "Period", "Slash",
    "IntlBackslash",
    "CapsLock",
    "Insert", "Delete", "Home", "End", "PageUp", "PageDown",
    "Numpad0", "Numpad1", "Numpad2", "Numpad3", "Numpad4", "Numpad5", "Numpad6", "Numpad7", "Numpad8", "Numpad9",
    "NumpadPeriod", "NumpadAdd", "NumpadSubtract", "NumpadMultiply", "NumpadDivide", "NumpadEnter",
};

/** The names of the mouse inputs in files, in the order of EMouseInput */
static constexpr FStringView MouseInputNames[] = {
    "Left", "Right", "Middle", "Back", "Forward",
    "MotionX", "MotionY", "Wheel",
    "Motion",
};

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

/** The names of the touch inputs in files, in the order of ETouchInput */
static constexpr FStringView TouchInputNames[] = {
    "Press",
    "Tap", "SwipeLeft", "SwipeRight", "SwipeUp", "SwipeDown",
    "DragX", "DragY",
    "Drag",
};
// clang-format on

static_assert(GetArrayCount(KeyNames) == static_cast<int32>(EKey::Count),
    "Every key in EKey needs a file name, in the order of EKey.");
static_assert(GetArrayCount(MouseInputNames) == static_cast<int32>(EMouseInput::Count),
    "Every mouse input needs a file name.");

static_assert(GetArrayCount(GamepadInputNames) == static_cast<int32>(EGamepadInput::Count),
    "Every gamepad input needs a file name.");
static_assert(GetArrayCount(TouchInputNames) == static_cast<int32>(ETouchInput::Count), "Every touch input needs a file name.");

/** The names of the devices in files, in the order of EInputDevice */
static constexpr FStringView DeviceNames[] = {"Keyboard", "Mouse", "Gamepad", "Touch"};

/** The input names of each device, in the order of EInputDevice */
static constexpr TArrayView<const FStringView> DeviceInputNames[] = {KeyNames, MouseInputNames, GamepadInputNames, TouchInputNames};

static_assert(GetArrayCount(DeviceNames) == static_cast<int32>(EInputDevice::Count), "Every device needs a file name.");
static_assert(GetArrayCount(DeviceInputNames) == static_cast<int32>(EInputDevice::Count), "Every device needs input names.");

bool FInputSource::IsValid() const
{
    return Code < DeviceInputNames[static_cast<int32>(Device)].Num();
}

bool FInputSource::Is2D() const
{
    return *this == FromGamepad(EGamepadInput::LeftStick) || *this == FromGamepad(EGamepadInput::RightStick)
        || *this == FromMouse(EMouseInput::Motion) || *this == FromTouch(ETouchInput::Drag);
}

bool FInputSource::IsAnalog() const
{
    return (Device == EInputDevice::Gamepad && Code >= static_cast<uint8>(EGamepadInput::LeftStickX)) || IsMotion();
}

bool FInputSource::IsMotion() const
{
    return (Device == EInputDevice::Mouse && Code >= static_cast<uint8>(EMouseInput::MotionX))
        || (Device == EInputDevice::Touch && Code >= static_cast<uint8>(ETouchInput::DragX));
}

bool FInputSource::Overlaps(const FInputSource& Other) const
{
    return *this == Other || HasAxis(Other) || Other.HasAxis(*this);
}

bool FInputSource::HasAxis(const FInputSource& Axis) const
{
    if (*this == FromMouse(EMouseInput::Motion))
    {
        return Axis == FromMouse(EMouseInput::MotionX) || Axis == FromMouse(EMouseInput::MotionY);
    }
    if (*this == FromTouch(ETouchInput::Drag))
    {
        return Axis == FromTouch(ETouchInput::DragX) || Axis == FromTouch(ETouchInput::DragY);
    }
    if (*this == FromGamepad(EGamepadInput::LeftStick))
    {
        return Axis == FromGamepad(EGamepadInput::LeftStickX) || Axis == FromGamepad(EGamepadInput::LeftStickY);
    }
    return *this == FromGamepad(EGamepadInput::RightStick)
        && (Axis == FromGamepad(EGamepadInput::RightStickX) || Axis == FromGamepad(EGamepadInput::RightStickY));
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

FString FInputSource::GetLabel() const
{
    if (Device == EInputDevice::Keyboard && IsValid())
    {
        return FString(SInputSubsystem::GetKeyName(static_cast<EKey>(Code)));
    }

    // A mouse button by its place alone would read as an arrow key
    const FString Name = LReflectionLibrary::MakePropertyDisplayName(GetInputName(), false);
    return Device == EInputDevice::Mouse ? FString::Format("Mouse {}", Name) : Name;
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
    return FInputSource(static_cast<EInputDevice>(Device), static_cast<uint8>(Index));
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
