#include "Input/Subsystems/SInputSubsystem.h"

#include "Core/Settings/Registries/MSettingRegistry.h"
#include "Input/Libraries/LInputActionFileLibrary.h"
#include "Input/Objects/MToolsPointerOwner.h"
#include "Platform/Objects/MWindow.h"
#include "UI/Libraries/LUILibrary.h"
#include "UI/Objects/MUIContext.h"
#include "World/Objects/MSession.h"
#include "World/Registries/MComponentRegistry.h"

#include <SDL3/SDL_events.h>
#include <SDL3/SDL_gamepad.h>
#include <SDL3/SDL_mouse.h>
#include <SDL3/SDL_scancode.h>

static constexpr FLogCategory LogInput = FLogCategory("Input");

// The number of the finger that the left mouse button is; no platform counts so far
static constexpr uint64 MouseFinger = ~0ull;

bool SInputSubsystem::IsKeyDown(EKey Key) const
{
    return Current.Keys[ToIndex(Key)];
}

bool SInputSubsystem::WasKeyPressed(EKey Key) const
{
    const int32 Index = ToIndex(Key);
    return Current.Keys[Index] && !Previous.Keys[Index];
}

bool SInputSubsystem::WasKeyReleased(EKey Key) const
{
    const int32 Index = ToIndex(Key);
    return !Current.Keys[Index] && Previous.Keys[Index];
}

bool SInputSubsystem::IsMouseButtonDown(EMouseButton Button) const
{
    return Current.MouseButtons[static_cast<int32>(Button)];
}

bool SInputSubsystem::WasMouseButtonPressed(EMouseButton Button) const
{
    const int32 Index = static_cast<int32>(Button);
    return Current.MouseButtons[Index] && !Previous.MouseButtons[Index];
}

TResult<void> SInputSubsystem::AddActions(const FInputActionSet& Set)
{
    return Actions.AddSet(Set);
}

TResult<void> SInputSubsystem::AddActions(const MAssetRegistry& Assets, FAssetId Id)
{
    const TResult<FInputActionSet> Set = LInputActionFileLibrary::Load(Assets, Id);
    ENGINE_RETURN_IF_ERROR(Set);
    return Actions.AddSet(Set.GetValue());
}

void SInputSubsystem::ClearActions()
{
    Actions.Clear();
}

FInputActionId SInputSubsystem::FindAction(FStringView Name) const
{
    return Actions.FindAction(Name);
}

TResult<void> SInputSubsystem::RequireActions(TArrayView<const FStringView> Names) const
{
    for (const FStringView Name : Names)
    {
        if (!FindAction(Name).IsValid())
        {
            return MakeError("The input actions have no '{}'. Add it to the game's input file.", Name);
        }
    }
    return {};
}

bool SInputSubsystem::ActivateContext(FStringView Name)
{
    return Actions.ActivateContext(Name);
}

void SInputSubsystem::DeactivateContext(FStringView Name)
{
    Actions.DeactivateContext(Name);
}

bool SInputSubsystem::IsContextActive(FStringView Name) const
{
    return Actions.IsContextActive(Name);
}

bool SInputSubsystem::IsActionActive(FInputActionId Action) const
{
    return Actions.IsActive(Action);
}

bool SInputSubsystem::WasActionPressed(FInputActionId Action) const
{
    return Actions.WasPressed(Action);
}

bool SInputSubsystem::WasActionReleased(FInputActionId Action) const
{
    return Actions.WasReleased(Action);
}

float SInputSubsystem::GetAxis(FInputActionId Action) const
{
    return Actions.GetAxis(Action);
}

FVector2 SInputSubsystem::GetAxis2D(FInputActionId Action) const
{
    return Actions.GetAxis2D(Action);
}

FString SInputSubsystem::GetActionKeys(FInputActionId Action) const
{
    // The keyboard and the mouse are used together
    TArray<FString> Names;
    for (const FInputBinding& Binding : Actions.GetBindings(Action))
    {
        const EInputDevice Device = Binding.Input.Device == EInputDevice::Mouse ? EInputDevice::Keyboard : Binding.Input.Device;
        if (Device == PlayerDevice)
        {
            Names.AddUnique(Binding.Input.GetLabel());
        }
    }
    return FString::Join(Names, " / ");
}

FStringView SInputSubsystem::GetKeyName(EKey Key)
{
    // clang-format off
    static constexpr FStringView Names[] = {
        "A", "B", "C", "D", "E", "F", "G", "H", "I", "J", "K", "L", "M",
        "N", "O", "P", "Q", "R", "S", "T", "U", "V", "W", "X", "Y", "Z",
        "0", "1", "2", "3", "4", "5", "6", "7", "8", "9",
        "F1", "F2", "F3", "F4", "F5", "F6", "F7", "F8", "F9", "F10", "F11", "F12",
        "Escape", "Enter", "Space", "Tab", "Backspace",
        "`",
        "Left", "Right", "Up", "Down",
        "Left Shift", "Right Shift", "Left Ctrl", "Right Ctrl", "Left Alt", "Right Alt",
        "-", "=", "[", "]", "\\",
        ";", "'", ",", ".", "/",
        "Intl \\",
        "Caps Lock",
        "Insert", "Delete", "Home", "End", "Page Up", "Page Down",
        "Num 0", "Num 1", "Num 2", "Num 3", "Num 4", "Num 5", "Num 6", "Num 7", "Num 8", "Num 9",
        "Num .", "Num +", "Num -", "Num *", "Num /", "Num Enter",
    };
    // clang-format on
    static_assert(GetArrayCount(Names) == KeyCount, "Every key in EKey needs a name, in the order of EKey.");
    return Names[ToIndex(Key)];
}

void SInputSubsystem::BeginFrame()
{
    Previous = Current;
    Current.Keys = HeldKeys;
    Current.MouseButtons = HeldMouseButtons;
    MouseMotion = {};
    Current.MouseWheel = 0.0f;
    bMouseCaptured = bCaptureAsked && !bMouseFreed;
    bCaptureAsked = false;
    AskWindowHold();

    // The panels of the tools lie over all that the game draws, so they are asked first
    Pointers.Offer(*Tools);
    Pointers.BeginFrame();
}

void SInputSubsystem::Initialize(MSession& Session)
{
    Settings = Session.FindSubsystem<MSettingRegistry>();
}

void SInputSubsystem::DriveAction(FStringView Name, FVector2 Value)
{
    if (const FInputActionId Action = Actions.FindAction(Name); Action.IsValid())
    {
        Actions.Drive(Action, Value);
    }
}

void SInputSubsystem::ListenTo(MWindow& InWindow, TArray<EKey> InToolKeys)
{
    Window = &InWindow;
    ToolKeys = MoveTemp(InToolKeys);
    EventListenerId = InWindow.AddEventListener([this](const SDL_Event& Event)
    {
        OnWindowEvent(Event);
    });
}

void SInputSubsystem::ListenToAll(MWindow& InWindow)
{
    ListenTo(InWindow, {});
    bHearsAll = true;

    // The window told of the gamepads that were there when it opened, long ago
    OpenFirstGamepad();
}

TOptional<FInputSource> SInputSubsystem::FindPressed(bool bWholeSticks) const
{
    const auto WentDown = [this](FInputSource Source)
    {
        return Current.Read(Source).Length() >= MInputActions::PressThreshold
            && Previous.Read(Source).Length() < MInputActions::PressThreshold;
    };
    for (int32 Index = 0; Index < KeyCount; ++Index)
    {
        if (const FInputSource Source = FInputSource::FromKey(static_cast<EKey>(Index)); WentDown(Source))
        {
            return Source;
        }
    }
    for (int32 Index = 0; Index < FInputDeviceState::MouseButtonCount; ++Index)
    {
        if (const FInputSource Source = FInputSource::FromMouse(static_cast<EMouseInput>(Index)); WentDown(Source))
        {
            return Source;
        }
    }
    if (Current.MouseWheel != 0.0f)
    {
        return FInputSource::FromMouse(EMouseInput::Wheel);
    }

    // Whole sticks come before their axes, which move with them
    for (int32 Index = static_cast<int32>(EGamepadInput::Count) - 1; Index >= 0; --Index)
    {
        const FInputSource Source = FInputSource::FromGamepad(static_cast<EGamepadInput>(Index));
        if ((bWholeSticks || !Source.Is2D()) && WentDown(Source))
        {
            return Source;
        }
    }
    return {};
}

void SInputSubsystem::RegisterSubsystem(MComponentRegistry& Types)
{
    FSubsystemType Type;
    Type.Scope = ESubsystemScope::Session;
    Type.Phase = EFramePhase::BeginFrame;
    Types.RegisterSubsystem<SInputSubsystem>(Type);
}

SInputSubsystem::SInputSubsystem() : Tools(MakeUnique<MToolsPointerOwner>()) {}

SInputSubsystem::~SInputSubsystem()
{
    Deinitialize();
}

void SInputSubsystem::Deinitialize()
{
    CloseGamepad();
    Settings = nullptr;
    if (Window != nullptr)
    {
        Window->RemoveEventListener(EventListenerId);
        Window = nullptr;
    }
}

void SInputSubsystem::AskWindowHold()
{
    if (Window != nullptr && !bHearsAll)
    {
        Window->HoldMouse(bMouseCaptured);
    }
}

void SInputSubsystem::OnWindowEvent(const SDL_Event& Event)
{
    // Only the window this input listens to calls it, so Window is set here
    switch (Event.type)
    {
    case SDL_EVENT_KEY_DOWN:
    case SDL_EVENT_KEY_UP:
        // Keys typed into a text field do not reach gameplay, except tool keys
        if (!Event.key.repeat
            && (bHearsAll || !Window->IsKeyboardTaken() || !Event.key.down || IsToolKey(static_cast<uint32>(Event.key.scancode))))
        {
            OnKeyEvent(static_cast<uint32>(Event.key.scancode), Event.key.down);
        }
        break;

    case SDL_EVENT_MOUSE_MOTION:
        OnMouseMotion(FVector2(Event.motion.xrel, Event.motion.yrel));
        if (!bMouseCaptured)
        {
            MovePointers(FVector2(Event.motion.x, Event.motion.y));
        }
        break;

    case SDL_EVENT_MOUSE_BUTTON_DOWN:
    case SDL_EVENT_MOUSE_BUTTON_UP:
        OnMouseButton(Event.button);
        break;

    case SDL_EVENT_MOUSE_WHEEL:
        // The hidden cursor of a held mouse may rest over something, which then gets no say
        if (bHearsAll || bMouseCaptured || !Pointers.ClaimWheel(FVector2(Event.wheel.mouse_x, Event.wheel.mouse_y)))
        {
            OnMouseWheel(Event.wheel.y);
        }
        break;

    case SDL_EVENT_FINGER_DOWN:
    case SDL_EVENT_FINGER_MOTION:
    case SDL_EVENT_FINGER_UP:
    case SDL_EVENT_FINGER_CANCELED:
        OnFinger(Event.tfinger);
        break;

    case SDL_EVENT_GAMEPAD_ADDED:
        OnGamepadAdded(static_cast<uint32>(Event.gdevice.which));
        break;

    case SDL_EVENT_GAMEPAD_REMOVED:
        OnGamepadRemoved(static_cast<uint32>(Event.gdevice.which));
        break;

    case SDL_EVENT_WINDOW_FOCUS_LOST:
        // Keys and buttons released while another window has focus never send an event
        ReleaseAll();
        break;

    default:
        break;
    }
}

void SInputSubsystem::OnMouseButton(const SDL_MouseButtonEvent& Event)
{
    // A press that the game does not get never went down for it. Releases always reach it. On the panels of the tools the mouse stays one
    const FVector2 Position = FVector2(Event.x, Event.y);
    const bool bFinger = Event.button == SDL_BUTTON_LEFT && GetTouchSettings().bMouseIsFinger && !Tools->ClaimWheel(Position);
    const EPointerKind Kind = bFinger ? EPointerKind::Finger : EPointerKind::Mouse;
    if (!Event.down)
    {
        Pointers.End(EPointerKind::Mouse, Event.button);
        if (Event.button == SDL_BUTTON_LEFT)
        {
            Pointers.End(EPointerKind::Finger, MouseFinger);
        }
        OnMouseButtonEvent(Event.button, false);
    }
    else if (bHearsAll || bMouseCaptured)
    {
        OnMouseButtonEvent(Event.button, true);
    }
    else if (Pointers.Begin(Kind, bFinger ? MouseFinger : Event.button, Position) && !bFinger)
    {
        OnMouseButtonEvent(Event.button, true);
    }
}

void SInputSubsystem::OnFinger(const SDL_TouchFingerEvent& Event)
{
    // The platform tells places in parts of the window
    const FVector2 Position = FVector2(Event.x, Event.y) * Window->GetSizeInPoints();
    if (Event.type == SDL_EVENT_FINGER_DOWN)
    {
        PlayerDevice = EInputDevice::Touch;
        Pointers.Begin(EPointerKind::Finger, Event.fingerID, Position);
        return;
    }
    Pointers.Move(EPointerKind::Finger, Event.fingerID, Position, GetTapDistance());
    if (Event.type != SDL_EVENT_FINGER_MOTION)
    {
        Pointers.End(EPointerKind::Finger, Event.fingerID, Event.type == SDL_EVENT_FINGER_CANCELED);
    }
}

void SInputSubsystem::MovePointers(FVector2 Position)
{
    for (uint64 Button = SDL_BUTTON_LEFT; Button <= SDL_BUTTON_X2; ++Button)
    {
        Pointers.Move(EPointerKind::Mouse, Button, Position, GetTapDistance());
    }
    Pointers.Move(EPointerKind::Finger, MouseFinger, Position, GetTapDistance());
}

const FTouchSettings& SInputSubsystem::GetTouchSettings() const
{
    static const FTouchSettings Usual;
    return Settings != nullptr ? Settings->GetSettings<FTouchSettings>() : Usual;
}

float SInputSubsystem::GetTapDistance() const
{
    return GetTouchSettings().TapDistance * Window->GetUIScale();
}

bool SInputSubsystem::IsToolKey(uint32 Scancode) const
{
    const TOptional<EKey> Key = FindKey(Scancode);
    for (const EKey ToolKey : ToolKeys)
    {
        if (Key == ToolKey)
        {
            return true;
        }
    }
    return false;
}

void SInputSubsystem::OnMouseMotion(FVector2 Motion)
{
    MouseMotion += Motion;
}

void SInputSubsystem::OnMouseWheel(float Notches)
{
    Current.MouseWheel += Notches;
}

void SInputSubsystem::OnKeyEvent(uint32 Scancode, bool bIsDown)
{
    if (const TOptional<EKey> Key = FindKey(Scancode))
    {
        // A press that ends in the frame it came in still counts: the key stays down until the next frame
        const int32 Index = ToIndex(Key.GetValue());
        HeldKeys[Index] = bIsDown;
        PlayerDevice = bIsDown ? EInputDevice::Keyboard : PlayerDevice;
        Current.Keys[Index] = bIsDown || WasKeyPressed(Key.GetValue());
    }
}

void SInputSubsystem::OnMouseButtonEvent(uint8 Button, bool bIsDown)
{
    // The platform numbers the buttons from 1: left, middle, right, then the two side buttons
    static constexpr EMouseButton Buttons[] = {
        EMouseButton::Left, EMouseButton::Middle, EMouseButton::Right, EMouseButton::Back, EMouseButton::Forward};
    if (Button >= 1 && Button <= GetArrayCount(Buttons))
    {
        const EMouseButton Pressed = Buttons[Button - 1];
        HeldMouseButtons[static_cast<int32>(Pressed)] = bIsDown;
        PlayerDevice = bIsDown ? EInputDevice::Keyboard : PlayerDevice;
        Current.MouseButtons[static_cast<int32>(Pressed)] = bIsDown || WasMouseButtonPressed(Pressed);
    }
}

void SInputSubsystem::OnGamepadAdded(uint32 InstanceId)
{
    if (Gamepad != nullptr)
    {
        return;
    }
    Gamepad = SDL_OpenGamepad(static_cast<SDL_JoystickID>(InstanceId));
    if (Gamepad == nullptr)
    {
        LLogLibrary::Warning(LogInput, "Cannot open the gamepad: {}.", SDL_GetError());
        return;
    }
    GamepadInstanceId = InstanceId;
    PlayerDevice = EInputDevice::Gamepad;
    const char* const Name = SDL_GetGamepadName(Gamepad);
    GamepadName = FString(Name != nullptr ? Name : "Gamepad");
    LLogLibrary::Info(LogInput, "Using the gamepad '{}'.", GamepadName);
}

void SInputSubsystem::OnGamepadRemoved(uint32 InstanceId)
{
    if (Gamepad == nullptr || InstanceId != GamepadInstanceId)
    {
        return;
    }
    LLogLibrary::Info(LogInput, "The gamepad '{}' was disconnected.", GamepadName);
    CloseGamepad();

    // Another connected gamepad takes over
    OpenFirstGamepad();
}

void SInputSubsystem::OpenFirstGamepad()
{
    int32 Count = 0;
    if (SDL_JoystickID* const Ids = SDL_GetGamepads(&Count))
    {
        if (Count > 0)
        {
            OnGamepadAdded(static_cast<uint32>(Ids[0]));
        }
        SDL_free(Ids);
    }
}

void SInputSubsystem::CloseGamepad()
{
    if (Gamepad != nullptr)
    {
        SDL_CloseGamepad(Gamepad);
    }
    Gamepad = nullptr;
    GamepadInstanceId = 0;
    PlayerDevice = PlayerDevice == EInputDevice::Gamepad ? EInputDevice::Keyboard : PlayerDevice;
    GamepadName.Clear();
    Current.GamepadButtons.Fill(false);
    Current.GamepadAxes.Fill(0.0f);
}

void SInputSubsystem::OnAway(bool bAway)
{
    // What the player lets go of meanwhile never sends an event
    if (bAway)
    {
        ReleaseAll();
    }
}

void SInputSubsystem::ReleaseAll()
{
    Current.Keys.Fill(false);
    Current.MouseButtons.Fill(false);
    HeldKeys.Fill(false);
    HeldMouseButtons.Fill(false);
    Pointers.CancelAll();
    bMouseCaptured = false;
    bCaptureAsked = false;
    AskWindowHold();
}

void SInputSubsystem::OnFrame(float DeltaTime)
{
    // First, as a button on the screen drives an action in this frame already
    Pointers.Update(DeltaTime);
    ReadGamepad();
    ReadTouch();

    // Actions read mouse motion only while the game holds the mouse; Y is flipped to up positive
    Current.MouseMotion = bMouseCaptured ? FVector2(MouseMotion.X, -MouseMotion.Y) : FVector2::Zero();

    // Muted actions see devices at rest, so held actions end as if released
    if (bActionsMuted)
    {
        const FInputDeviceState Idle;
        Actions.ClearDriven();
        Actions.Update(Idle, Idle, DeltaTime);
        return;
    }
    Actions.Update(Current, Previous, DeltaTime);
}

void SInputSubsystem::ReadGamepad()
{
    // It is read once a frame. Its buttons and axes are in the order of EGamepadInput
    if (Gamepad == nullptr)
    {
        return;
    }
    bool bUsed = false;
    for (int32 Index = 0; Index < FInputDeviceState::GamepadButtonCount; ++Index)
    {
        Current.GamepadButtons[Index] = SDL_GetGamepadButton(Gamepad, static_cast<SDL_GamepadButton>(Index));
        bUsed = bUsed || Current.GamepadButtons[Index];
    }
    for (int32 Index = 0; Index < FInputDeviceState::GamepadAxisCount; ++Index)
    {
        const SDL_GamepadAxis Axis = static_cast<SDL_GamepadAxis>(Index);
        const float Value = LMathLibrary::Clamp(static_cast<float>(SDL_GetGamepadAxis(Gamepad, Axis)) / 32767.0f, -1.0f, 1.0f);

        // The platform counts down as positive on the sticks; up is positive here
        const bool bVertical = Axis == SDL_GAMEPAD_AXIS_LEFTY || Axis == SDL_GAMEPAD_AXIS_RIGHTY;
        Current.GamepadAxes[Index] = bVertical ? -Value : Value;
        bUsed = bUsed || LMathLibrary::Abs(Value) >= MInputActions::PressThreshold;
    }
    PlayerDevice = bUsed ? EInputDevice::Gamepad : PlayerDevice;
}

void SInputSubsystem::ReadTouch()
{
    if (Window == nullptr)
    {
        return;
    }

    // Most games run without a finger most of the time
    const bool bFingers = Pointers.GetAll().ContainsByPredicate([](const FPointer& Pointer) { return Pointer.Kind == EPointerKind::Finger; });
    if (!bFingers)
    {
        Current.Touches.Fill(false);
        Current.TouchDrag = FVector2::Zero();
        return;
    }
    PlayerDevice = EInputDevice::Touch;
    const bool bSwipes = Actions.Reads([](FInputSource Source)
    {
        return Source.Device == EInputDevice::Touch && Source.Code >= static_cast<uint8>(ETouchInput::SwipeLeft) && Source.Code <= static_cast<uint8>(ETouchInput::SwipeDown);
    });
    FVector2 Position;
    FVector2 Size = Window->GetSizeInPoints();
    if (FVector2 Shown; MUIContext::FindCurrent() != nullptr && LUILibrary::GetGameArea(Position, Shown) && Shown.Y > 0.0f)
    {
        Size = Shown;
    }
    Gestures.Update(FTouchInput(Pointers.GetAll(), GetTouchSettings(), Window->GetUIScale(), Size.Y, bSwipes), Current);
}

TOptional<EKey> SInputSubsystem::FindKey(uint32 Scancode)
{
    // One key and its platform scancode
    struct FKeyMapping final
    {
        /** The engine key */
        EKey Key;

        /** The platform scancode, a physical key position */
        SDL_Scancode Scancode;
    };

    // clang-format off
    static constexpr FKeyMapping KeyMappings[] = {
        {EKey::A, SDL_SCANCODE_A}, {EKey::B, SDL_SCANCODE_B}, {EKey::C, SDL_SCANCODE_C},
        {EKey::D, SDL_SCANCODE_D}, {EKey::E, SDL_SCANCODE_E}, {EKey::F, SDL_SCANCODE_F},
        {EKey::G, SDL_SCANCODE_G}, {EKey::H, SDL_SCANCODE_H}, {EKey::I, SDL_SCANCODE_I},
        {EKey::J, SDL_SCANCODE_J}, {EKey::K, SDL_SCANCODE_K}, {EKey::L, SDL_SCANCODE_L},
        {EKey::M, SDL_SCANCODE_M}, {EKey::N, SDL_SCANCODE_N}, {EKey::O, SDL_SCANCODE_O},
        {EKey::P, SDL_SCANCODE_P}, {EKey::Q, SDL_SCANCODE_Q}, {EKey::R, SDL_SCANCODE_R},
        {EKey::S, SDL_SCANCODE_S}, {EKey::T, SDL_SCANCODE_T}, {EKey::U, SDL_SCANCODE_U},
        {EKey::V, SDL_SCANCODE_V}, {EKey::W, SDL_SCANCODE_W}, {EKey::X, SDL_SCANCODE_X},
        {EKey::Y, SDL_SCANCODE_Y}, {EKey::Z, SDL_SCANCODE_Z},

        {EKey::Num0, SDL_SCANCODE_0}, {EKey::Num1, SDL_SCANCODE_1}, {EKey::Num2, SDL_SCANCODE_2},
        {EKey::Num3, SDL_SCANCODE_3}, {EKey::Num4, SDL_SCANCODE_4}, {EKey::Num5, SDL_SCANCODE_5},
        {EKey::Num6, SDL_SCANCODE_6}, {EKey::Num7, SDL_SCANCODE_7}, {EKey::Num8, SDL_SCANCODE_8},
        {EKey::Num9, SDL_SCANCODE_9},

        {EKey::F1, SDL_SCANCODE_F1}, {EKey::F2, SDL_SCANCODE_F2}, {EKey::F3, SDL_SCANCODE_F3},
        {EKey::F4, SDL_SCANCODE_F4}, {EKey::F5, SDL_SCANCODE_F5}, {EKey::F6, SDL_SCANCODE_F6},
        {EKey::F7, SDL_SCANCODE_F7}, {EKey::F8, SDL_SCANCODE_F8}, {EKey::F9, SDL_SCANCODE_F9},
        {EKey::F10, SDL_SCANCODE_F10}, {EKey::F11, SDL_SCANCODE_F11}, {EKey::F12, SDL_SCANCODE_F12},

        {EKey::Escape, SDL_SCANCODE_ESCAPE}, {EKey::Enter, SDL_SCANCODE_RETURN},
        {EKey::Space, SDL_SCANCODE_SPACE}, {EKey::Tab, SDL_SCANCODE_TAB},
        {EKey::Backspace, SDL_SCANCODE_BACKSPACE}, {EKey::Grave, SDL_SCANCODE_GRAVE},

        {EKey::Left, SDL_SCANCODE_LEFT}, {EKey::Right, SDL_SCANCODE_RIGHT},
        {EKey::Up, SDL_SCANCODE_UP}, {EKey::Down, SDL_SCANCODE_DOWN},

        {EKey::LeftShift, SDL_SCANCODE_LSHIFT}, {EKey::RightShift, SDL_SCANCODE_RSHIFT},
        {EKey::LeftControl, SDL_SCANCODE_LCTRL}, {EKey::RightControl, SDL_SCANCODE_RCTRL},
        {EKey::LeftAlt, SDL_SCANCODE_LALT}, {EKey::RightAlt, SDL_SCANCODE_RALT},

        {EKey::Minus, SDL_SCANCODE_MINUS}, {EKey::Equals, SDL_SCANCODE_EQUALS},
        {EKey::LeftBracket, SDL_SCANCODE_LEFTBRACKET}, {EKey::RightBracket, SDL_SCANCODE_RIGHTBRACKET},
        {EKey::Backslash, SDL_SCANCODE_BACKSLASH}, {EKey::Semicolon, SDL_SCANCODE_SEMICOLON},
        {EKey::Apostrophe, SDL_SCANCODE_APOSTROPHE}, {EKey::Comma, SDL_SCANCODE_COMMA},
        {EKey::Period, SDL_SCANCODE_PERIOD}, {EKey::Slash, SDL_SCANCODE_SLASH},
        {EKey::IntlBackslash, SDL_SCANCODE_NONUSBACKSLASH}, {EKey::CapsLock, SDL_SCANCODE_CAPSLOCK},

        {EKey::Insert, SDL_SCANCODE_INSERT}, {EKey::Delete, SDL_SCANCODE_DELETE},
        {EKey::Home, SDL_SCANCODE_HOME}, {EKey::End, SDL_SCANCODE_END},
        {EKey::PageUp, SDL_SCANCODE_PAGEUP}, {EKey::PageDown, SDL_SCANCODE_PAGEDOWN},

        {EKey::Numpad0, SDL_SCANCODE_KP_0}, {EKey::Numpad1, SDL_SCANCODE_KP_1},
        {EKey::Numpad2, SDL_SCANCODE_KP_2}, {EKey::Numpad3, SDL_SCANCODE_KP_3},
        {EKey::Numpad4, SDL_SCANCODE_KP_4}, {EKey::Numpad5, SDL_SCANCODE_KP_5},
        {EKey::Numpad6, SDL_SCANCODE_KP_6}, {EKey::Numpad7, SDL_SCANCODE_KP_7},
        {EKey::Numpad8, SDL_SCANCODE_KP_8}, {EKey::Numpad9, SDL_SCANCODE_KP_9},
        {EKey::NumpadPeriod, SDL_SCANCODE_KP_PERIOD}, {EKey::NumpadAdd, SDL_SCANCODE_KP_PLUS},
        {EKey::NumpadSubtract, SDL_SCANCODE_KP_MINUS}, {EKey::NumpadMultiply, SDL_SCANCODE_KP_MULTIPLY},
        {EKey::NumpadDivide, SDL_SCANCODE_KP_DIVIDE}, {EKey::NumpadEnter, SDL_SCANCODE_KP_ENTER},
    };
    // clang-format on

    // A key added to EKey without an entry here is a build error
    static_assert(GetArrayCount(KeyMappings) == KeyCount, "Every EKey needs exactly one entry in KeyMappings.");

    for (const FKeyMapping& Mapping : KeyMappings)
    {
        if (static_cast<uint32>(Mapping.Scancode) == Scancode)
        {
            return Mapping.Key;
        }
    }
    return {};
}

int32 SInputSubsystem::ToIndex(EKey Key)
{
    ENGINE_CHECKF(Key < EKey::Count, "Key {} is not a valid key.", static_cast<int32>(Key));
    return static_cast<int32>(Key);
}
