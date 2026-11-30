#pragma once

#include "CoreMinimal.h"

// Physical keys, named after the US keyboard layout. EKey::W is the key in the W
// position on every layout, so WASD controls also work on AZERTY keyboards
// clang-format off
enum class EKey : uint8
{
    A, B, C, D, E, F, G, H, I, J, K, L, M,
    N, O, P, Q, R, S, T, U, V, W, X, Y, Z,

    Num0, Num1, Num2, Num3, Num4, Num5, Num6, Num7, Num8, Num9,

    F1, F2, F3, F4, F5, F6, F7, F8, F9, F10, F11, F12,

    Escape, Enter, Space, Tab, Backspace,
    Grave, // The key left of 1 on a US keyboard, which opens the console

    Left, Right, Up, Down,

    LeftShift, RightShift, LeftControl, RightControl, LeftAlt, RightAlt,

    Count, // The number of keys; not a key
};
// clang-format on

// The keyboard state of the current frame
//
// Owner of:   which keys are down in this frame and in the previous one
// Writes:     only the application, from platform events
// Reads:      IsKeyDown, WasKeyPressed, WasKeyReleased
// Events:     none
// Uses:       Core
// Saved:      nothing
class MInput final
{
public: // Functions
    /** True while the key is held */
    [[nodiscard]] bool IsKeyDown(EKey Key) const;

    /** True only in the frame the key went down */
    [[nodiscard]] bool WasKeyPressed(EKey Key) const;

    /** True only in the frame the key went up */
    [[nodiscard]] bool WasKeyReleased(EKey Key) const;

    /** The name of Key as a US keyboard shows it, such as "F1", "A" or "Space", for menus and hints */
    [[nodiscard]] static FStringView GetKeyName(EKey Key);

private:
    // The application owns the frame loop and is the only writer of the key state
    friend class MApplication;

    /** Remembers this frame's state as the previous frame's */
    void BeginFrame();

    /** Records that the key with the platform Scancode went down or up */
    void OnKeyEvent(uint32 Scancode, bool bIsDown);

    /** Marks every key as up */
    void ReleaseAllKeys();

    /** The key for a platform scancode, or nothing for a key that has no EKey */
    [[nodiscard]] static TOptional<EKey> FindKey(uint32 Scancode);

    /** The array index of Key. Checks that Key is a real key */
    [[nodiscard]] static int32 ToIndex(EKey Key);

private: // Variables
    /** Number of keys */
    static constexpr int32 KeyCount = static_cast<int32>(EKey::Count);

    /** True for each key that is down in this frame */
    TStaticArray<bool, KeyCount> CurrentKeys;

    /** True for each key that was down in the previous frame */
    TStaticArray<bool, KeyCount> PreviousKeys;
};
