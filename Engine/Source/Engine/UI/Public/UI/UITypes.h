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

// What was clicked on a task progress row in the frame
enum class EUITaskClick : uint8
{
    None,
    Row,    // The row, away from Cancel
    Cancel, // The row's Cancel
};

// Where a canvas over an area draws: under every panel, or into the panel being drawn
enum class EUICanvasLayer : uint8
{
    BehindPanels,
    CurrentPanel,
};

// A font of the UI layer's font atlas, drawn at any size; empty when there is none
struct FUIFont final
{
    /** True when it names a font */
    [[nodiscard]] bool IsValid() const { return Font != nullptr; }

    /** The atlas's font */
    struct ImFont* Font = nullptr;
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

// How much space the UI uses
enum class EUIDensity : uint8
{
    Compact,     // 22 px rows and 20 px fields: the default
    Comfortable, // 26 px rows and fields, for touchpads and large screens
};

// What a piece of text or a badge means, which picks its color
enum class EUITone : uint8
{
    Normal,  // Values, names and titles
    Muted,   // Labels and descriptions
    Faint,   // Hints, counts and disabled text
    Quiet,   // Notes beside other text: defaults, sources, times
    Dim,     // Empty values, such as a dash in a table
    Accent,  // Focus, selection and the primary action
    Ok,      // Built, passed, connected
    Warning, // Warnings and play-in-editor
    Error,   // Errors and destructive actions
    Agent,   // Anything an AI agent did
    Prefab,  // Prefab instances, commands and code
};

// The two colors of a chip or a tag
struct FUIChipColors final
{
    /** The fill */
    FColor Background;

    /** The text */
    FColor Text;
};

// The colors of a button of each kind
struct FUIButtonColors final
{
    /** The fill at rest */
    FColor Fill;

    /** The fill under the mouse */
    FColor Hovered;

    /** The fill while held down */
    FColor Pressed;

    /** The outline */
    FColor Border;

    /** The label */
    FColor Text;
};

// Where a panel sits in the default layout
enum class EUIDock : uint8
{
    Left,
    Right,       // The whole right side
    RightTop,    // The upper part of the right side, such as an outliner
    RightBottom, // The lower part of the right side, such as details
    Bottom,
    Center,
    Floating, // Not docked: a window the user can place
};

// What a drag carries over a canvas: whether it is over it now, whether it was let go there
// in this frame, and what it carries
struct FUIDrop final
{
    /** True while a drag of the asked kind is over the canvas */
    bool bOver = false;

    /** True in the frame it was let go over the canvas */
    bool bDropped = false;

    /** What the drag carries, such as an asset's id */
    FString Payload{};
};

// A panel that an application, a game or a plugin adds to the UI. The UI draws it in a
// window that the user can dock, move and close

// The icons of the UI. Each value is the character of the icon in the icon font, which is
// merged into the text fonts, so an icon can sit inside any label
//
//     SUI::Button("Build", EUIButton::Primary, EUIIcon::Build);
enum class EUIIcon : uint16
{
    None = 0, // No icon
    Play = 0xE13C, // Start play
    Pause = 0xE12E, // Pause play
    Step = 0xE160, // Advance one frame
    Stop = 0xE167, // Stop play
    Select = 0xE1C3, // The select tool
    Move = 0xE121, // The move tool
    Rotate = 0xE149, // The rotate tool
    Scale = 0xE2EC, // The scale tool
    Entity = 0xE061, // An entity
    Prefab = 0xE529, // A prefab
    Scene = 0xE110, // A scene or level
    Folder = 0xE0D7, // A closed folder
    FolderOpen = 0xE247, // An open folder
    Sprite = 0xE0F6, // An image or sprite
    Sound = 0xE122, // A sound
    Search = 0xE151, // Search
    Reference = 0xE102, // A reference to another object
    Lock = 0xE10B, // Read-only
    Reset = 0xE148, // Reset to the default value
    Agent = 0xE1BB, // An AI agent
    Warning = 0xE193, // A warning
    Check = 0xE06C, // Done or checked
    Package = 0xE129, // A package or build output
    Settings = 0xE154, // Settings
    Plus = 0xE13D, // Add
    Close = 0xE1B2, // Close or remove
    ChevronRight = 0xE06F, // A collapsed tree node
    ChevronDown = 0xE06D, // An expanded tree node
    File = 0xE0C0, // A file
    Build = 0xE0EC, // Build
    Moon = 0xE11E, // The engine
    Documentation = 0xE05F, // Documentation
    Template = 0xE207, // A template
    NewProject = 0xE0D9, // A new project
    Delete = 0xE18E, // Delete
    Copy = 0xE09E, // Copy
    Visible = 0xE0BA, // Visible
    Hidden = 0xE0BB, // Hidden
    Info = 0xE0F9, // Information
    Error = 0xE077, // An error
    Success = 0xE226, // A success
    Filter = 0xE0DC, // Filter
    Terminal = 0xE181, // A command line
    Refresh = 0xE145, // Refresh or rebuild
    ExternalLink = 0xE0B9, // Opens outside the application
    More = 0xE0B6, // More actions
    Code = 0xE093, // Code
    Cancel = 0xE084, // Cancel
    History = 0xE1F5, // History
    Save = 0xE14D, // Save
    Undo = 0xE2A1, // Undo
    Redo = 0xE2A0, // Redo
    Grid = 0xE0E9, // A grid
    Maximize = 0xE112, // Maximize
    Minimize = 0xE11A, // Minimize
    Home = 0xE0F5, // Home
    Star = 0xE176, // Favorite
    Gamepad = 0xE0DF, // Input from controllers and keys
    Braces = 0xE36A, // Data
    Palette = 0xE1DD, // Colors and styles
    Film = 0xE0D0, // An animation of frames
    Type = 0xE198, // A font, or text
    LayoutPanel = 0xE471, // A screen of UI
};
