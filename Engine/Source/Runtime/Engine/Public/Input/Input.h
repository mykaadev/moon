#pragma once

#include "CoreMinimal.h"
#include "Input/InputActions.h"
#include "Input/InputDevices.h"

// The input devices of the current frame and the actions made of them: the keys, the mouse
// buttons, the first gamepad, and the actions of the .input files the game adds. Gameplay
// reads actions; tools and quick tests can read keys
//
//     Thrust = Input.FindAction("Thrust");          // once, such as in OnStart
//     Input.ActivateContext("Flight");
//     if (Input.IsActionActive(Thrust)) { ... }
//
// Owner of:   the device states of this frame and the last, the open gamepad, the input actions
// Writes:     the application, from platform events; AddActions, ActivateContext, DeactivateContext
// Reads:      the key, mouse and action queries, GetDevices, GetActions, GetGamepadName
// Events:     none
// Uses:       Core, the platform layer
// Saved:      nothing
class MInput final
{
public: // Functions
    /** No devices down and no actions */
    MInput() = default;

    MInput(const MInput&) = delete;
    MInput& operator=(const MInput&) = delete;

    /** True while the key is held */
    [[nodiscard]] bool IsKeyDown(EKey Key) const;

    /** True only in the frame the key went down */
    [[nodiscard]] bool WasKeyPressed(EKey Key) const;

    /** True only in the frame the key went up */
    [[nodiscard]] bool WasKeyReleased(EKey Key) const;

    /** True while the mouse button is held */
    [[nodiscard]] bool IsMouseButtonDown(EMouseButton Button) const;

    /** True only in the frame the mouse button went down */
    [[nodiscard]] bool WasMouseButtonPressed(EMouseButton Button) const;

    /** Adds the contexts and actions of an .input file. Fails when a context name is taken or an action changes type */
    TResult<void> AddActions(const FInputActionSet& Set);

    /** Removes every context and action; ids found before turn invalid. An editor clears them when a game it plays stops */
    void ClearActions();

    /** The action named Name; an invalid id when there is none */
    [[nodiscard]] FInputActionId FindAction(FStringView Name) const;

    /** Turns a context on, so its bindings are read. Returns false when there is no such context */
    bool ActivateContext(FStringView Name);

    /** Turns a context off */
    void DeactivateContext(FStringView Name);

    /** True while the context is on */
    [[nodiscard]] bool IsContextActive(FStringView Name) const;

    /** True while the action fires */
    [[nodiscard]] bool IsActionActive(FInputActionId Action) const;

    /** True in the frame the action starts firing */
    [[nodiscard]] bool WasActionPressed(FInputActionId Action) const;

    /** True in the frame the action stops firing */
    [[nodiscard]] bool WasActionReleased(FInputActionId Action) const;

    /** The value of a one-axis action, from -1 to 1 */
    [[nodiscard]] float GetAxis(FInputActionId Action) const;

    /** The value of a 2D action, no longer than 1; X is right, Y is forward */
    [[nodiscard]] FVector2 GetAxis2D(FInputActionId Action) const;

    /** The actions, their contexts and what happened to them this frame, for tools */
    [[nodiscard]] const MInputActions& GetActions() const { return Actions; }

    /** The state of every device in this frame, for tools */
    [[nodiscard]] const FInputDeviceState& GetDevices() const { return Current; }

    /** The name of the gamepad in use, or empty when none is connected */
    [[nodiscard]] const FString& GetGamepadName() const { return GamepadName; }

    /** The name of Key as a US keyboard shows it, such as "F1", "A" or "Space", for menus and hints */
    [[nodiscard]] static FStringView GetKeyName(EKey Key);

private:
    // The application owns the frame loop and is the only writer of the device state
    friend class MApplication;

    /** Remembers this frame's state as the previous frame's */
    void BeginFrame();

    /** Records that the key with the platform Scancode went down or up */
    void OnKeyEvent(uint32 Scancode, bool bIsDown);

    /** Records that the platform mouse Button went down or up */
    void OnMouseButtonEvent(uint8 Button, bool bIsDown);

    /** Opens the gamepad with the platform id InstanceId when none is open */
    void OnGamepadAdded(uint32 InstanceId);

    /** Closes the gamepad with the platform id InstanceId, and opens another one when there is one */
    void OnGamepadRemoved(uint32 InstanceId);

    /** Closes the gamepad. The application calls it before it shuts the platform layer down */
    void CloseGamepad();

    /** Marks every key and button as up */
    void ReleaseAll();

    /** Reads the gamepad, then evaluates the actions. DeltaTime is the real time since the last frame, in seconds */
    void UpdateActions(float DeltaTime);

    /** The key for a platform scancode, or nothing for a key that has no EKey */
    [[nodiscard]] static TOptional<EKey> FindKey(uint32 Scancode);

    /** The array index of Key. Checks that Key is a real key */
    [[nodiscard]] static int32 ToIndex(EKey Key);

private: // Variables
    /** Number of keys */
    static constexpr int32 KeyCount = static_cast<int32>(EKey::Count);

    /** The devices in this frame */
    FInputDeviceState Current;

    /** The devices in the previous frame */
    FInputDeviceState Previous;

    /** The actions of the .input files */
    MInputActions Actions;

    /** The gamepad in use, or null */
    struct SDL_Gamepad* Gamepad = nullptr;

    /** The platform id of the gamepad in use */
    uint32 GamepadInstanceId = 0;

    /** The name of the gamepad in use, or empty */
    FString GamepadName;
};
