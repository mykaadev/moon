#pragma once

#include "Assets/FAssetId.h"
#include "CoreMinimal.h"
#include "Input/Data/FInputDeviceState.h"
#include "Input/InputTypes.h"
#include "Input/MInputActions.h"
#include "World/MSubsystem.h"

// The input devices of the current frame and the actions made of them: the keys, the mouse
// buttons, the first gamepad, and the actions of the .input files the game adds. Gameplay
// reads actions; tools and quick tests can read keys
//
//     MInput& Input = *GetWorld().FindSubsystem<MInput>();
//     Thrust = Input.FindAction("Thrust");          // once, such as in OnSetup
//     if (Input.IsActionActive(Thrust)) { ... }
class MInput final : public MSubsystem
{
public: // Functions
    /** Registers the input with Types as a subsystem of the session, run at the start of each frame */
    static void RegisterSubsystem(class MComponentRegistry& Types);

    /** No devices down and no actions */
    MInput() = default;

    /** Disconnects, unless the session did so already */
    ~MInput() override;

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

    /** How far the mouse moved in this frame, X right and Y down, in window pixels with the system's mouse speed
     *  applied where the platform allows, held or not. For tools; a game binds an action to Mouse.Motion */
    [[nodiscard]] FVector2 GetMouseMotion() const { return MouseMotion; }

    /** Asks to hold the mouse in the next frame: the cursor hides and stays where it is, and only the motion reads. Ask
     *  in every frame it should stay held, from a per-frame update rather than a fixed step; a frame without the
     *  request lets it go */
    void CaptureMouse() { bCaptureAsked = true; }

    /** True while the mouse is held, from the frame after the request */
    [[nodiscard]] bool IsMouseCaptured() const { return bMouseCaptured; }

    /** Adds the contexts and actions of an .input file. Fails when a context name is taken or an action changes type */
    TResult<void> AddActions(const FInputActionSet& Set);

    /** Loads the .input asset Id of Assets and adds its contexts and actions */
    TResult<void> AddActions(const class MAssetRegistry& Assets, FAssetId Id);

    /** Removes every context and action; ids found before turn invalid. An editor clears them when a game it plays
     *  stops */
    void ClearActions();

    /** The action named Name; an invalid id when there is none */
    [[nodiscard]] FInputActionId FindAction(FStringView Name) const;

    /** Fails with the first of Names that is not an action, so a game checks its .input file once at start */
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

    /** The value of a one-axis action: from -1 to 1 for Axis1D, how much to change by in this frame for Delta1D */
    [[nodiscard]] float GetAxis(FInputActionId Action) const;

    /** The value of a 2D action: X is right, Y is forward or up. No longer than 1 for Axis2D; how much to change by in
     *  this frame for Delta2D */
    [[nodiscard]] FVector2 GetAxis2D(FInputActionId Action) const;

    /** Mutes the actions, or lets them be read again: while muted every action is idle, as in an editor that runs the
     *  game without giving it the controls. The keys and buttons still read for tools */
    void SetActionsMuted(bool bMuted) { bActionsMuted = bMuted; }

    /** True while the actions are muted */
    [[nodiscard]] bool AreActionsMuted() const { return bActionsMuted; }

    /** The actions, their contexts and what happened to them this frame, for tools */
    [[nodiscard]] const MInputActions& GetActions() const { return Actions; }

    /** The state of every device in this frame, for tools */
    [[nodiscard]] const FInputDeviceState& GetDevices() const { return Current; }

    /** The name of the gamepad in use, or empty when none is connected */
    [[nodiscard]] const FString& GetGamepadName() const { return GamepadName; }

    /** The name of Key as a US keyboard shows it, such as "F1", "A" or "Space", for menus and hints */
    [[nodiscard]] static FStringView GetKeyName(EKey Key);

    /** The inputs that drive Action, for people: its keys, or its gamepad inputs while a gamepad is connected, such as
     *  "W / Up" */
    [[nodiscard]] FString GetActionKeys(FInputActionId Action) const;

    /** Remembers this frame's state as the previous frame's, clears the motion and the wheel, and holds the mouse when the last frame
     *  asked. The application calls it before the window pumps the frame's events */
    void BeginFrame();

    /**
     * Listens to the events of Window from now on: the devices get what the UI does not keep, as the window records it, and ToolKeys still reach
     * them while the UI has the keyboard. Holds the mouse in Window while the input holds it
     */
    void ListenTo(class MWindow& InWindow, TArray<EKey> InToolKeys);

    /**
     * Listens to every event of Window, also what the UI keeps, for a tool that reads keys by itself, such as one that
     * asks for a key to bind. It never holds the mouse, so the game's input beside it goes on as before
     */
    void ListenToAll(class MWindow& InWindow);

    /** The input that went down in this frame, for picking one by pressing it: a key, a mouse or gamepad button, the wheel
     *  or a trigger, or a stick, as one of its axes unless bWholeSticks. Nothing when none did */
    [[nodiscard]] TOptional<FInputSource> FindPressed(bool bWholeSticks) const;

    /** Closes the gamepad and stops listening to the window. The session ends before the window closes, as the platform layer stops with it */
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

    /** Reads the gamepad, then evaluates the actions. DeltaTime is the real time since the last frame, in seconds */
    void OnFrame(float DeltaTime) override;

    /** The key for a platform scancode, or nothing for a key that has no EKey */
    [[nodiscard]] static TOptional<EKey> FindKey(uint32 Scancode);

private:
    /** Hands a platform event to the devices, unless the UI keeps it */
    void OnWindowEvent(const union SDL_Event& Event);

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

    /** True for each key that a hand holds right now; Current keeps a key that was only tapped down for one frame */
    TStaticArray<bool, FInputDeviceState::KeyCount> HeldKeys;

    /** True for each mouse button that a hand holds right now */
    TStaticArray<bool, FInputDeviceState::MouseButtonCount> HeldMouseButtons;

    /** The actions of the .input files */
    MInputActions Actions;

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

    /** The window whose events the input reads, or null */
    class MWindow* Window = nullptr;

    /** True when the input also hears what the UI keeps */
    bool bHearsAll = false;

    /** The id of the input's listener on the window's events */
    uint32 EventListenerId = 0;

    /** Keys that reach the devices while the UI has the keyboard, such as the developer tools' keys */
    TArray<EKey> ToolKeys;
};
