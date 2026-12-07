#pragma once

#include "CoreMinimal.h"
#include "Input/InputTypes.h"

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

    /** True for an input that gives values between its ends, such as a stick or a trigger, rather than only down or
     *  up */
    [[nodiscard]] bool IsAnalog() const;

    /** The name of the input on its device as written in files, such as "W" or "LeftStick" */
    [[nodiscard]] FStringView GetInputName() const;

    /** The name as written in files, such as "Keyboard.W" */
    [[nodiscard]] FString GetName() const;

    /** The input with the name Name, compared without regard to case. Empty for an unknown name */
    [[nodiscard]] static TOptional<FInputSource> FromName(FStringView Name);

    /** The index of Name in Names, compared without regard to case, or IndexNone */
    [[nodiscard]] static int32 FindName(TArrayView<const FStringView> Names, FStringView Name);

    /** Equal when the device and the input are */
    [[nodiscard]] constexpr bool operator==(const FInputSource& Other) const = default;

public: // Variables
    /** The device */
    EInputDevice Device = EInputDevice::Keyboard;

    /** The input on the device: an EKey, an EMouseButton or an EGamepadInput */
    uint8 Code = 0;
};
