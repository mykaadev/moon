#pragma once

#include "Core/Types/CoreTypes.h"

// The icons a module can pick for its tools, named after what each picture shows
enum class EUIIcon : uint8
{
    None,               // No icon
    Play,               // A triangle pointing right
    Pause,              // Two upright bars
    SkipForward,        // A triangle against a bar
    Square,             // A square
    MousePointer,       // A mouse pointer
    Move,               // Four arrows from the middle
    RotateCw,           // A circle with a clockwise arrow
    Scaling,            // A square with an arrow from its corner
    Box,                // A cube
    Layers,             // Three stacked sheets
    Map,                // A folded map
    Folder,             // A closed folder
    FolderOpen,         // An open folder
    Image,              // A picture with a sun and a hill
    Music,              // Two music notes
    Search,             // A magnifying glass
    Link,               // Two chain links
    Lock,               // A closed padlock
    RotateCcw,          // A circle with an anticlockwise arrow
    Bot,                // A robot's head
    TriangleAlert,      // An exclamation mark in a triangle
    Check,              // A check mark
    Package,            // A closed parcel
    Settings,           // A cog
    Plus,               // A plus sign
    X,                  // A diagonal cross
    ChevronLeft,        // An angle pointing left
    ChevronRight,       // An angle pointing right
    ChevronDown,        // An angle pointing down
    File,               // A sheet with a folded corner
    Hammer,             // A hammer
    Moon,               // A crescent moon
    BookOpen,           // An open book
    LayoutTemplate,     // Three boxes of a page layout
    FolderPlus,         // A folder with a plus sign
    Trash,              // A bin
    Copy,               // Two overlapping sheets
    Eye,                // An open eye
    EyeOff,             // An eye with a line through it
    Info,               // An "i" in a circle
    CircleAlert,        // An exclamation mark in a circle
    CircleCheck,        // A check mark in a circle
    Funnel,             // A funnel
    Terminal,           // A prompt and a cursor
    RefreshCw,          // Two arrows in a circle
    ExternalLink,       // An arrow out of a box
    Ellipsis,           // Three dots
    Code,               // Two angle brackets
    CircleX,            // A cross in a circle
    History,            // A clock with an arrow around it
    Save,               // A floppy disk
    Undo,               // An arrow that turns back left
    Redo,               // An arrow that turns back right
    Grid,               // A three by three grid
    Maximize,           // Four outward corners
    Minimize,           // Four inward corners
    House,              // A house
    Star,               // A star
    Gamepad,            // A game controller
    Braces,             // Two curly braces
    Palette,            // A painter's palette
    Film,               // A strip of film
    Type,               // A capital T
    LayoutPanelTop,     // A wide box above two small boxes
    ChevronUp,          // An angle pointing up
    Magnet,             // A horseshoe magnet
    Globe,              // A globe with its lines
    Video,              // A film camera
    Count,              // Not an icon: the number of icons
};

// The named colors a module can pick for its types of things
enum class EUIHue : uint8
{
    Gray,   // A light gray
    Blue,   // A soft blue
    Steel,  // A gray blue
    Cyan,   // A light cyan
    Teal,   // A green blue
    Mint,   // A cool green
    Green,  // A yellow green
    Sand,   // A muted yellow
    Gold,   // A pale orange yellow
    Amber,  // A deep yellow
    Orange, // A soft orange
    Pink,   // A soft pink
    Violet, // A soft violet
};

// What a piece of text or a badge means, which picks its color
enum class EUITone : uint8
{
    Normal,  // Values, names and titles
    Muted,   // Labels and descriptions
    Faint,   // Hints, counts, units, times and section labels
    Quiet,   // Disabled things
    Dim,     // Empty values, such as a dash in a table
    Accent,  // Focus, selection and the primary action
    Ok,      // Built, passed, connected
    Warning, // Warnings and play-in-editor
    Error,   // Errors and destructive actions
    Special, // Things set apart from the rest, such as an agent's work
    Code,    // Commands, code and command-line values
};
