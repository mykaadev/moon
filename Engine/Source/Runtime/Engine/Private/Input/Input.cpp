#include "Input/Input.h"

#include <SDL3/SDL_scancode.h>

#include <cstddef>
#include <iterator>

bool MInput::IsKeyDown(EKey Key) const
{
    return CurrentKeys[ToIndex(Key)];
}

bool MInput::WasKeyPressed(EKey Key) const
{
    const int32 Index = ToIndex(Key);
    return CurrentKeys[Index] && !PreviousKeys[Index];
}

bool MInput::WasKeyReleased(EKey Key) const
{
    const int32 Index = ToIndex(Key);
    return !CurrentKeys[Index] && PreviousKeys[Index];
}

FStringView MInput::GetKeyName(EKey Key)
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
    };
    // clang-format on
    static_assert(std::size(Names) == static_cast<std::size_t>(KeyCount), "Every key in EKey needs a name, in the order of EKey.");
    return Names[ToIndex(Key)];
}

void MInput::BeginFrame()
{
    PreviousKeys = CurrentKeys;
}

void MInput::OnKeyEvent(uint32 Scancode, bool bIsDown)
{
    if (const TOptional<EKey> Key = FindKey(Scancode))
    {
        CurrentKeys[ToIndex(Key.GetValue())] = bIsDown;
    }
}

void MInput::ReleaseAllKeys()
{
    CurrentKeys.Fill(false);
}

TOptional<EKey> MInput::FindKey(uint32 Scancode)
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
    };
    // clang-format on

    // A key added to EKey without an entry here is a build error
    static_assert(std::size(KeyMappings) == static_cast<std::size_t>(KeyCount),
        "Every EKey needs exactly one entry in KeyMappings.");

    for (const FKeyMapping& Mapping : KeyMappings)
    {
        if (static_cast<uint32>(Mapping.Scancode) == Scancode)
        {
            return Mapping.Key;
        }
    }
    return {};
}

int32 MInput::ToIndex(EKey Key)
{
    ENGINE_CHECKF(Key < EKey::Count, "Key {} is not a valid key.", static_cast<int32>(Key));
    return static_cast<int32>(Key);
}
