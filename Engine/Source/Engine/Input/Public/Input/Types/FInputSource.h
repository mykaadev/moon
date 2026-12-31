#pragma once

#include "Core/CoreMinimal.h"
#include "Core/Reflection/Types/ReflectionTypes.h"
#include "Input/Types/InputTypes.h"

// One input of one device, such as Keyboard.W; a source made empty names no input
struct FInputSource final
{
public: // Functions
    /** A key */
    static constexpr FInputSource FromKey(EKey Key) { return FInputSource(EInputDevice::Keyboard, static_cast<uint8>(Key)); }

    /** A mouse input, such as a button or its motion */
    static constexpr FInputSource FromMouse(EMouseInput Input) { return FInputSource(EInputDevice::Mouse, static_cast<uint8>(Input)); }

    /** A gamepad input */
    static constexpr FInputSource FromGamepad(EGamepadInput Input) { return FInputSource(EInputDevice::Gamepad, static_cast<uint8>(Input)); }

    /** What a finger does */
    static constexpr FInputSource FromTouch(ETouchInput Input) { return FInputSource(EInputDevice::Touch, static_cast<uint8>(Input)); }

    /** True when it names an input of its device */
    [[nodiscard]] bool IsValid() const;

    /** True for an input with two axes, such as a gamepad stick or the mouse's motion */
    [[nodiscard]] bool Is2D() const;

    /** True for an input that gives values between its ends, such as a stick or trigger */
    [[nodiscard]] bool IsAnalog() const;

    /** True for an input that tells how far something moved this frame, such as mouse motion */
    [[nodiscard]] bool IsMotion() const;

    /** True when Other reads the same part of the device, such as a stick and one of its axes */
    [[nodiscard]] bool Overlaps(const FInputSource& Other) const;

    /** The name of the input on its device as written in files, such as "W" or "LeftStick" */
    [[nodiscard]] FStringView GetInputName() const;

    /** The name as written in files, such as "Keyboard.W" */
    [[nodiscard]] FString GetName() const;

    /** The name for people, such as "Left Stick" or "Mouse Left" */
    [[nodiscard]] FString GetLabel() const;

    /** The input with the name Name, compared without regard to case. Empty for an unknown name */
    [[nodiscard]] static TOptional<FInputSource> FromName(FStringView Name);

    /** The index of Name in Names, compared without regard to case, or IndexNone */
    [[nodiscard]] static int32 FindName(TArrayView<const FStringView> Names, FStringView Name);

    /** Equal when the device and the input are */
    [[nodiscard]] constexpr bool operator==(const FInputSource& Other) const = default;

private:
    /** True when this has two axes and Axis is one of them */
    [[nodiscard]] bool HasAxis(const FInputSource& Axis) const;

public: // Variables
    /** The device */
    EInputDevice Device = EInputDevice::Keyboard;

    /** The input on the device: an EKey, an EMouseInput, an EGamepadInput or an ETouchInput; 255 names none */
    uint8 Code = 255;
};

// An input is a value that reflected properties may hold; files hold its name
template <>
struct TPropertyType<FInputSource>
{
    static constexpr EPropertyType Type = EPropertyType::Name;

    /** The name, such as "Keyboard.W", or empty for no input */
    [[nodiscard]] static FString ToText(const FInputSource& Value) { return Value.IsValid() ? Value.GetName() : FString(); }

    /** The input named Text, compared without regard to case, or nothing */
    [[nodiscard]] static TOptional<FInputSource> FromText(FStringView Text) { return FInputSource::FromName(Text); }
};
