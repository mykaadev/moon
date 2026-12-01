#pragma once

#include "CoreMinimal.h"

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

// The colors of the UI: dark graphite surfaces, one accent, and status colors
struct FUIColors final
{
    /** Title bars and sidebars */
    FColor Chrome = FColor::FromHex(0x0C0E11);

    /** Behind docked panels */
    FColor Base = FColor::FromHex(0x111317);

    /** Every panel, and the even rows of striped lists */
    FColor Panel = FColor::FromHex(0x181B21);

    /** The odd rows of striped lists: outliners, details, logs and tables */
    FColor RowAlt = FColor::FromHex(0x1C1F26);

    /** Popups and menus */
    FColor Raised = FColor::FromHex(0x1D2027);

    /** Category and component headers, and table headers */
    FColor Section = FColor::FromHex(0x20242C);

    /** The title strip of a panel */
    FColor PanelHeader = FColor::FromHex(0x15181D);

    /** Text fields, code and logs */
    FColor Field = FColor::FromHex(0x0F1115);

    /** Rows, buttons and fields under the mouse */
    FColor Hover = FColor::FromHex(0x262A33);

    /** Panel edges and field borders */
    FColor Line = FColor::FromHex(0x2B303A);

    /** Lines inside panels: between columns and under headers */
    FColor LineSoft = FColor::FromHex(0x23272F);

    /** Secondary buttons */
    FColor Control = FColor::FromHex(0x252932);

    /** The border of secondary buttons */
    FColor ControlLine = FColor::FromHex(0x333944);

    /** Behind pictures: thumbnails, template previews and empty viewports */
    FColor Picture = FColor::FromHex(0x151A24);

    /** Border of menus, popups and notifications */
    FColor PopupLine = FColor::FromHex(0x353B47);

    /** Border of destructive buttons and of error notifications */
    FColor DangerLine = FColor::FromHex(0x5A2A30);

    /** The selected option of a segmented control */
    FColor ControlActive = FColor::FromHex(0x2A2F39);

    /** Values, names and titles */
    FColor Text = FColor::FromHex(0xE4E7EC);

    /** Labels and descriptions */
    FColor TextMuted = FColor::FromHex(0xA0A7B4);

    /** Hints, counts and disabled text */
    FColor TextFaint = FColor::FromHex(0x858D9B);

    /** Notes beside other text: defaults, sources, times */
    FColor TextQuiet = FColor::FromHex(0x6B7280);

    /** Empty values, such as a dash in a table */
    FColor TextDim = FColor::FromHex(0x4A505C);

    /** Log lines and code */
    FColor TextCode = FColor::FromHex(0xC5CAD3);

    /** Focus, selection, the primary action and the "differs from default" dot. Nothing decorative */
    FColor Accent = FColor::FromHex(0x86A9F4);

    /** Text on the accent color, such as the label of a primary button */
    FColor OnAccent = FColor::FromHex(0x0D1220);

    /** Built, passed, connected */
    FColor Ok = FColor::FromHex(0x7DCB9A);

    /** Warnings and the play-in-editor frame */
    FColor Warning = FColor::FromHex(0xE6B061);

    /** Errors and destructive actions */
    FColor Error = FColor::FromHex(0xEE7D86);

    /** Anything an AI agent did */
    FColor Agent = FColor::FromHex(0xC2B0F4);

    /** Prefab instances, commands and code */
    FColor Prefab = FColor::FromHex(0x8FD3E0);

    /** The X axis in gizmos: forward and depth */
    FColor AxisX = FColor::FromHex(0xEE6B6B);

    /** The Y axis in gizmos: right */
    FColor AxisY = FColor::FromHex(0x7DCB7A);

    /** The Z axis in gizmos: up */
    FColor AxisZ = FColor::FromHex(0x6E9BF5);

    /** The edge of a field that points at something missing, such as a deleted asset */
    FColor Missing = FColor::FromHex(0xC44FB5);

    /** The text of a field that points at something missing */
    FColor MissingText = FColor::FromHex(0xF09BE4);

    /** Chips and tags with plain text: background */
    FColor ChipNeutral = FColor::FromHex(0x2A2F39);

    /** Chips and tags with plain text: text */
    FColor ChipNeutralText = FColor::FromHex(0xC5CAD3);

    /** Chips and tags with quiet text, such as counts: background */
    FColor ChipMuted = FColor::FromHex(0x20242C);

    /** Chips and tags with quiet text: text */
    FColor ChipMutedText = FColor::FromHex(0xA0A7B4);

    /** Accent chips, such as "You" or "Next": background */
    FColor ChipAccent = FColor::FromHex(0x1D2740);

    /** Accent chips: text */
    FColor ChipAccentText = FColor::FromHex(0xA9C2F8);

    /** Success chips, such as "Built": background */
    FColor ChipOk = FColor::FromHex(0x16301F);

    /** Success chips: text */
    FColor ChipOkText = FColor::FromHex(0x8FDCAB);

    /** Warning chips, such as "Playing" or "Folder not found": background */
    FColor ChipWarning = FColor::FromHex(0x3A2E14);

    /** Warning chips: text */
    FColor ChipWarningText = FColor::FromHex(0xF2CC8F);

    /** Error chips, such as "Build failed": background */
    FColor ChipError = FColor::FromHex(0x3A1A1E);

    /** Error chips: text */
    FColor ChipErrorText = FColor::FromHex(0xF5A3AA);

    /** Agent chips: background */
    FColor ChipAgent = FColor::FromHex(0x2A2440);

    /** Agent chips: text */
    FColor ChipAgentText = FColor::FromHex(0xC2B0F4);

    /** Prefab, command and CLI chips: background */
    FColor ChipPrefab = FColor::FromHex(0x15292E);

    /** Prefab, command and CLI chips: text */
    FColor ChipPrefabText = FColor::FromHex(0x8FD3E0);
};

// The two colors of a chip or a tag
struct FUIChipColors final
{
    /** The fill */
    FColor Background;

    /** The text */
    FColor Text;
};

// Sizes of the UI, in pixels before display scaling. Text sizes are em sizes, as in
// design tools: 12 px Inter is the body text
struct FUIMetrics final
{
public: // Functions
    /** The metrics of Density */
    [[nodiscard]] static FUIMetrics ForDensity(EUIDensity Density);

public: // Variables
    /** Space between the edge of a panel and its content */
    FVector2 WindowPadding{8.0f, 6.0f};

    /** Space inside buttons and fields, around their text */
    FVector2 FramePadding{6.0f, 3.0f};

    /** Space between widgets */
    FVector2 ItemSpacing{6.0f, 4.0f};

    /** Space inside table cells */
    FVector2 CellPadding{6.0f, 1.0f};

    /** Space between groups of widgets, so panels never feel crammed */
    float GroupSpacing = 10.0f;

    /** Corner radius of buttons, fields and tabs */
    float Rounding = 3.0f;

    /** Width of scroll bars */
    float ScrollbarSize = 10.0f;

    /** Height of a tree, table or property row */
    float RowHeight = 22.0f;

    /** Body text size */
    float TextSize = 12.0f;

    /** Monospace text size, for paths, ids, commands and logs */
    float MonoSize = 11.0f;

    /** Dialog title size */
    float TitleSize = 16.0f;

    /** Section label size, for labels written in capitals */
    float SectionSize = 10.0f;

    /** Small text size, for notes, tags and table headers */
    float SmallSize = 11.0f;

    /** Small monospace text size, for states and keys beside other text */
    float MonoSmallSize = 10.5f;
};

// The look of the UI: colors, sizes and the user's scale
//
//     FUIStyle Style = FUIStyle::Make(EUIDensity::Comfortable, 1.25f);
//     Application.GetUI().SetStyle(Style);
struct FUIStyle final
{
public: // Functions
    /** The default look at Density, with Scale on top of the display scale */
    [[nodiscard]] static FUIStyle Make(EUIDensity Density = EUIDensity::Compact, float Scale = 1.0f);

    /** The text color of Tone */
    [[nodiscard]] FColor GetToneColor(EUITone Tone) const;

    /** The fill and text colors of a chip or tag in Tone */
    [[nodiscard]] FUIChipColors GetChipColors(EUITone Tone) const;

public: // Variables
    /** The colors */
    FUIColors Colors;

    /** The sizes */
    FUIMetrics Metrics;

    /** The density that Metrics follow */
    EUIDensity Density = EUIDensity::Compact;

    /** The user's UI scale on top of the display scale, such as 1, 1.25 or 1.5 */
    float Scale = 1.0f;
};
