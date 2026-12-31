#pragma once

#include "Assets/Types/FAssetId.h"
#include "Core/CoreMinimal.h"
#include "Input/Objects/MInputActions.h"
#include "Input/Objects/MPointers.h"
#include "Input/Objects/MTouchGestures.h"
#include "Input/Types/FInputDeviceState.h"
#include "Input/Types/InputTypes.h"
#include "World/Subsystems/SSubsystem.h"

// The input devices of the current frame and the actions made of them
class SInputSubsystem final : public SSubsystem
{
public: // Functions
    /** Registers the input with Types as a subsystem of the session, run at the start of each frame */
    static void RegisterSubsystem(class MComponentRegistry& Types);

    /** No devices down and no actions */
    SInputSubsystem();

    /** Disconnects, unless the session did so already */
    ~SInputSubsystem() override;

    SInputSubsystem(const SInputSubsystem&) = delete;
    SInputSubsystem& operator=(const SInputSubsystem&) = delete;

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

    /** How far the mouse moved this frame, X right and Y down, in window pixels, held or not */
    [[nodiscard]] FVector2 GetMouseMotion() const { return MouseMotion; }

    /** Asks to hold the mouse next frame; ask every frame it should stay held */
    void CaptureMouse() { bCaptureAsked = true; }

    /** True while the mouse is held, from the frame after the request */
    [[nodiscard]] bool IsMouseCaptured() const { return bMouseCaptured; }

    /** While freed, the mouse is never held, so a tool around the game can be clicked */
    void SetMouseFreed(bool bFreed) { bMouseFreed = bFreed; }

    /** True while the mouse is freed from the game */
    [[nodiscard]] bool IsMouseFreed() const { return bMouseFreed; }

    /** Adds the contexts and actions of an .input file */
    TResult<void> AddActions(const FInputActionSet& Set);

    /** Loads the .input asset Id of Assets and adds its contexts and actions */
    TResult<void> AddActions(const class MAssetRegistry& Assets, FAssetId Id);

    /** Removes every context and action; ids found before turn invalid */
    void ClearActions();

    /** The action named Name; an invalid id when there is none */
    [[nodiscard]] FInputActionId FindAction(FStringView Name) const;

    /** Fails with the first of Names that is not an action */
    [[nodiscard]] TResult<void> RequireActions(TArrayView<const FStringView> Names) const;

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

    /** The value of a one-axis action, from -1 to 1 for Axis1D */
    [[nodiscard]] float GetAxis(FInputActionId Action) const;

    /** The value of a 2D action: X right, Y forward or up; at most length 1 for Axis2D */
    [[nodiscard]] FVector2 GetAxis2D(FInputActionId Action) const;

    /** Mutes the actions or lets them be read again; keys and buttons still read for tools */
    void SetActionsMuted(bool bMuted) { bActionsMuted = bMuted; }

    /** True while the actions are muted */
    [[nodiscard]] bool AreActionsMuted() const { return bActionsMuted; }

    /** The actions, their contexts and what happened to them this frame, for tools */
    [[nodiscard]] const MInputActions& GetActions() const { return Actions; }

    /** Lets something on the screen drive the action named Name in this frame, as a key that is held would; nothing for a name that is no action */
    void DriveAction(FStringView Name, FVector2 Value);

    /** The mouse buttons and the fingers that are down, and what they belong to */
    [[nodiscard]] MPointers& GetPointers() { return Pointers; }

    /** What the player used last: Keyboard for the keyboard and the mouse, Gamepad or Touch */
    [[nodiscard]] EInputDevice GetPlayerDevice() const { return PlayerDevice; }

    /** The state of every device in this frame, for tools */
    [[nodiscard]] const FInputDeviceState& GetDevices() const { return Current; }

    /** The name of the gamepad in use, or empty when none is connected */
    [[nodiscard]] const FString& GetGamepadName() const { return GamepadName; }

    /** The name of Key as a US keyboard shows it, such as "F1", "A" or "Space", for menus and hints */
    [[nodiscard]] static FStringView GetKeyName(EKey Key);

    /** The inputs that drive Action, for people, such as "W / Mouse Left": those of the device that the player used last */
    [[nodiscard]] FString GetActionKeys(FInputActionId Action) const;

    /** Remembers this frame's state as previous, clears motion and wheel */
    void BeginFrame();

    /** Finds the touch settings of Session */
    void Initialize(class MSession& Session) override;

    /** Listens to Window's events, except what the UI keeps; ToolKeys always get through */
    void ListenTo(class MWindow& InWindow, TArray<EKey> InToolKeys);

    /** Listens to every event of Window, also what the UI keeps; it never holds the mouse */
    void ListenToAll(class MWindow& InWindow);

    /** The input that went down this frame, for picking one by pressing it; nothing when none did */
    [[nodiscard]] TOptional<FInputSource> FindPressed(bool bWholeSticks) const;

    /** Closes the gamepad and stops listening to the window; the session ends first */
    void Deinitialize() override;

    /** Adds Motion to this frame's mouse motion */
    void OnMouseMotion(FVector2 Motion);

    /** Adds Notches to how far the wheel turned away from the user in this frame */
    void OnMouseWheel(float Notches);

    /** Records that the key with the platform Scancode went down or up */
    void OnKeyEvent(uint32 Scancode, bool bIsDown);

    /** Records that the platform mouse Button went down or up */
    void OnMouseButtonEvent(uint8 Button, bool bIsDown);

    /** Opens the gamepad with the platform id InstanceId when none is open */
    void OnGamepadAdded(uint32 InstanceId);

    /** Closes the gamepad with the platform id InstanceId, and opens another one when there is one */
    void OnGamepadRemoved(uint32 InstanceId);

    /** Marks every key and button as up, and lets the mouse go */
    void ReleaseAll();

    /** Tells what is on the screen of its presses, reads the gamepad and the fingers, then evaluates the actions */
    void OnFrame(float DeltaTime) override;
    void OnAway(bool bAway) override;

    /** The key for a platform scancode, or nothing for a key that has no EKey */
    [[nodiscard]] static TOptional<EKey> FindKey(uint32 Scancode);

private:
    /** Hands a platform event to the devices, unless the UI keeps it */
    void OnWindowEvent(const union SDL_Event& Event);

    /** Hands the press or release of a mouse button, the event Event, to what it belongs to */
    void OnMouseButton(const struct SDL_MouseButtonEvent& Event);

    /** Hands what a finger does, the event Event, to what it belongs to */
    void OnFinger(const struct SDL_TouchFingerEvent& Event);

    /** Moves the presses of the mouse to Position, in window points */
    void MovePointers(FVector2 Position);

    /** Reads the buttons and axes of the gamepad */
    void ReadGamepad();

    /** Makes taps, swipes and drags of the fingers */
    void ReadTouch();

    /** The times and distances of touch */
    [[nodiscard]] const FTouchSettings& GetTouchSettings() const;

    /** How far a press may go and still be a tap, in window points */
    [[nodiscard]] float GetTapDistance() const;

    /** True when the key with the platform Scancode is one of the tool keys */
    [[nodiscard]] bool IsToolKey(uint32 Scancode) const;

    /** Asks the window, when there is one, to hold the mouse while the input holds it */
    void AskWindowHold();

    /** Opens the first gamepad that is connected, when there is one */
    void OpenFirstGamepad();

    /** Closes the gamepad */
    void CloseGamepad();

    /** The array index of Key. Checks that Key is a real key */
    [[nodiscard]] static int32 ToIndex(EKey Key);

private: // Variables
    /** Number of keys */
    static constexpr int32 KeyCount = static_cast<int32>(EKey::Count);

    /** The devices in this frame */
    FInputDeviceState Current;

    /** The devices in the previous frame */
    FInputDeviceState Previous;

    /** True for each key that a hand holds right now */
    TStaticArray<bool, FInputDeviceState::KeyCount> HeldKeys;

    /** True for each mouse button that a hand holds right now */
    TStaticArray<bool, FInputDeviceState::MouseButtonCount> HeldMouseButtons;

    /** The actions of the .input files */
    MInputActions Actions;

    /** The mouse buttons and the fingers that are down */
    MPointers Pointers;

    /** What presses on the panels of the tools belong to */
    TUniquePtr<class MPointerOwner> Tools;

    /** Makes taps, swipes and drags of fingers */
    MTouchGestures Gestures;

    /** The settings, or null outside of a session */
    const class MSettingRegistry* Settings = nullptr;

    /** What the player used last */
    EInputDevice PlayerDevice = EInputDevice::Keyboard;

    /** The gamepad in use, or null */
    struct SDL_Gamepad* Gamepad = nullptr;

    /** The platform id of the gamepad in use */
    uint32 GamepadInstanceId = 0;

    /** The name of the gamepad in use, or empty */
    FString GamepadName;

    /** True while the actions are muted */
    bool bActionsMuted = false;

    /** The mouse's motion in this frame */
    FVector2 MouseMotion;

    /** True when this frame asked to hold the mouse */
    bool bCaptureAsked = false;

    /** True while the mouse is held */
    bool bMouseCaptured = false;

    /** True while the mouse is freed from the game */
    bool bMouseFreed = false;

    /** The window whose events the input reads, or null */
    class MWindow* Window = nullptr;

    /** True when the input also hears what the UI keeps */
    bool bHearsAll = false;

    /** The id of the input's listener on the window's events */
    uint32 EventListenerId = 0;

    /** Keys that reach the devices while the UI has the keyboard, such as the developer tools' keys */
    TArray<EKey> ToolKeys;
};
