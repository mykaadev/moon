#pragma once

#include "CoreMinimal.h"

// The kind of a button, which picks its look
enum class EUIButton : uint8
{
    Primary,   // The main action of a panel or dialog: one per view
    Secondary, // Any other action
    Ghost,     // A quiet action in a toolbar or a row
    Danger,    // An action that deletes or cannot be undone
    Outline,   // A toolbar action with a thin border
    Alert,     // An outlined action about a problem, such as the next hitch or stopping a recording
};

// A mouse button
enum class EUIMouseButton : uint8
{
    Left,
    Right,
    Middle,
};

// The look of an overlay: a window without a title bar at a fixed place
enum class EUIOverlay : uint8
{
    Strip,  // See-through chrome across the game, with an accent edge below, such as the console
    Corner, // A small see-through box over the game, such as the stats
    Popup,  // A raised box with a rounded border, such as suggestions
};

// How a log draws its lines
enum class EUILog : uint8
{
    Boxed, // Lines in a sunken box with a border, such as build output. Normal lines take the code color
    Rows,  // Striped 20 px rows on the panel, such as the Output Log. Normal lines take the code color
    Plain, // Lines on the surface below, such as a console or a list of events. Normal lines take the text color
};

// The fonts of the UI
enum class EUIFont : uint8
{
    Text,      // Body text: Inter
    Strong,    // Panel titles and headers: Inter semibold
    Mono,      // Paths, ids, commands and logs: JetBrains Mono
    Title,     // Dialog titles: Inter semibold, large
    Section,   // Section labels written in capitals: Inter semibold, small
    Small,     // Notes, tags and table headers: Inter, small
    MonoSmall, // States and keys beside other text: JetBrains Mono, small
};

// The surface of a panel, which picks its background
enum class EUISurface : uint8
{
    Chrome, // Sidebars and title bars
    Base,   // Behind panels
    Panel,  // A panel
    Raised, // A popup or a floating card
    Field,  // A sunken box for code or logs
};

// The kind of a notification
enum class EUINotify : uint8
{
    Info,
    Success,
    Warning,
    Error,
};

// What happened in a command field in this frame
enum class EUIFieldEvent : uint8
{
    None,      // Nothing, or the text changed
    Submitted, // The user pressed Enter
    Cancelled, // The user pressed Escape
};

// A key that a command field hands to its owner, which can replace the text in answer
enum class EUIFieldKey : uint8
{
    Tab,  // Complete what is typed
    Up,   // The previous suggestion or line
    Down, // The next suggestion or line
};

// What the user chose in a confirm dialog
enum class EUIConfirm : uint8
{
    Waiting,   // The dialog is closed, or still open
    Confirmed, // The user pressed the confirm button
    Cancelled, // The user pressed Cancel or Escape
};

// One column of a table
struct FUIColumn final
{
    /** The header text */
    FStringView Label;

    /** Fixed width in pixels before scaling, or 0 to share the remaining width */
    float Width = 0.0f;

    /** Share of the remaining width when Width is 0, compared with the other stretching columns */
    float Stretch = 1.0f;
};

// The limits and unit of a number field
struct FUIDragFloat final
{
    /** The smallest value, or the lowest float for no limit */
    float Min = -3.0e38f;

    /** The largest value, or the highest float for no limit */
    float Max = 3.0e38f;

    /** How much the value changes for each pixel the mouse moves */
    float Speed = 1.0f;

    /** The unit shown after the value, such as "cm/s" */
    FStringView Unit{};

    /** Digits after the decimal point */
    int32 Decimals = 2;

    /** A color for the field's left edge, such as an axis's red, green or blue; transparent for none */
    FColor Edge = FColor::Transparent();
};
