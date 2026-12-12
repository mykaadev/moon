#pragma once

#include "CoreMinimal.h"
#include "UI/UITypes.h"

// The colors of the UI: dark graphite surfaces, one accent, and status colors. Each is a
// property, so tools find a color by its name
struct FUIColors final
{
    /** Title bars and sidebars */
    MPROPERTY()
    FColor Chrome = FColor::FromHex(0x0C0E11);

    /** Behind docked panels */
    MPROPERTY()
    FColor Base = FColor::FromHex(0x111317);

    /** Every panel, and the even rows of striped lists */
    MPROPERTY()
    FColor Panel = FColor::FromHex(0x181B21);

    /** The odd rows of striped lists: outliners, details, logs and tables */
    MPROPERTY()
    FColor RowAlt = FColor::FromHex(0x1C1F26);

    /** Popups and menus */
    MPROPERTY()
    FColor Raised = FColor::FromHex(0x1D2027);

    /** Category and component headers, and table headers */
    MPROPERTY()
    FColor Section = FColor::FromHex(0x20242C);

    /** The title strip of a panel */
    MPROPERTY()
    FColor PanelHeader = FColor::FromHex(0x15181D);

    /** Text fields, code and logs */
    MPROPERTY()
    FColor Field = FColor::FromHex(0x0F1115);

    /** Rows, buttons and fields under the mouse */
    MPROPERTY()
    FColor Hover = FColor::FromHex(0x262A33);

    /** Panel edges and field borders */
    MPROPERTY()
    FColor Line = FColor::FromHex(0x2B303A);

    /** Lines inside panels: between columns and under headers */
    MPROPERTY()
    FColor LineSoft = FColor::FromHex(0x23272F);

    /** Secondary buttons */
    MPROPERTY()
    FColor Control = FColor::FromHex(0x252932);

    /** The border of secondary buttons */
    MPROPERTY()
    FColor ControlLine = FColor::FromHex(0x333944);

    /** Behind pictures: thumbnails, template previews and empty viewports */
    MPROPERTY()
    FColor Picture = FColor::FromHex(0x151A24);

    /** Border of menus, popups and notifications */
    MPROPERTY()
    FColor PopupLine = FColor::FromHex(0x353B47);

    /** Border of destructive buttons and of error notifications */
    MPROPERTY()
    FColor DangerLine = FColor::FromHex(0x5A2A30);

    /** The selected option of a segmented control */
    MPROPERTY()
    FColor ControlActive = FColor::FromHex(0x2A2F39);

    /** Values, names and titles */
    MPROPERTY()
    FColor Text = FColor::FromHex(0xE4E7EC);

    /** Labels and descriptions */
    MPROPERTY()
    FColor TextMuted = FColor::FromHex(0xA0A7B4);

    /** Hints, counts, units, times and section labels */
    MPROPERTY()
    FColor TextFaint = FColor::FromHex(0x858D9B);

    /** Disabled things, such as a menu item that cannot run now */
    MPROPERTY()
    FColor TextQuiet = FColor::FromHex(0x6B7280);

    /** Empty values, such as a dash in a table */
    MPROPERTY()
    FColor TextDim = FColor::FromHex(0x4A505C);

    /** Log lines and code */
    MPROPERTY()
    FColor TextCode = FColor::FromHex(0xC5CAD3);

    /** Focus, selection, the primary action and the "differs from default" dot. Nothing decorative */
    MPROPERTY()
    FColor Accent = FColor::FromHex(0x86A9F4);

    /** Text on the accent color, such as the label of a primary button */
    MPROPERTY()
    FColor OnAccent = FColor::FromHex(0x0D1220);

    /** Built, passed, connected */
    MPROPERTY()
    FColor Ok = FColor::FromHex(0x7DCB9A);

    /** Warnings and the play-in-editor frame */
    MPROPERTY()
    FColor Warning = FColor::FromHex(0xE6B061);

    /** Errors and destructive actions */
    MPROPERTY()
    FColor Error = FColor::FromHex(0xEE7D86);

    /** Things set apart from the rest, such as an agent's work */
    MPROPERTY()
    FColor Special = FColor::FromHex(0xC2B0F4);

    /** Commands, code and command-line values */
    MPROPERTY()
    FColor Code = FColor::FromHex(0x8FD3E0);

    /** Every folder icon: in trees, on tiles and in Details */
    MPROPERTY()
    FColor Folder = FColor::FromHex(0xE6B061);

    /** The icon of the folder being shown in a folder tree */
    MPROPERTY()
    FColor FolderCurrent = FColor::FromHex(0xF2CC8F);

    /** Scene assets */
    MPROPERTY()
    FColor KindScene = FColor::FromHex(0x86A9F4);

    /** Texture assets */
    MPROPERTY()
    FColor KindTexture = FColor::FromHex(0xA9D18E);

    /** Flipbook assets */
    MPROPERTY()
    FColor KindFlipbook = FColor::FromHex(0x7FD1B9);

    /** Sound assets */
    MPROPERTY()
    FColor KindSound = FColor::FromHex(0xC2A6F4);

    /** Font assets */
    MPROPERTY()
    FColor KindFont = FColor::FromHex(0xC5CAD3);

    /** Data assets */
    MPROPERTY()
    FColor KindData = FColor::FromHex(0xE6B061);

    /** Input action assets */
    MPROPERTY()
    FColor KindInput = FColor::FromHex(0xF2A27E);

    /** Widget assets */
    MPROPERTY()
    FColor KindWidget = FColor::FromHex(0xE58AB5);

    /** Style assets */
    MPROPERTY()
    FColor KindStyle = FColor::FromHex(0xD9C27E);

    /** Mesh assets, and entities that draw a mesh or a scatter */
    MPROPERTY()
    FColor KindMesh = FColor::FromHex(0x9FB8D8);

    /** Entities with a light: directional, point, spot or sky */
    MPROPERTY()
    FColor EntityLight = FColor::FromHex(0xF2CC8F);

    /** Entities with a camera */
    MPROPERTY()
    FColor EntityCamera = FColor::FromHex(0xC2A6F4);

    /** Entities with terrain */
    MPROPERTY()
    FColor EntityTerrain = FColor::FromHex(0xA9D18E);

    /** Entities with an area that shapes terrain */
    MPROPERTY()
    FColor EntityArea = FColor::FromHex(0xF2A27E);

    /** Any other entity, and assets of an unknown kind */
    MPROPERTY()
    FColor EntityOther = FColor::FromHex(0xC5CAD3);

    /** The gray hue that modules pick for their kinds of things */
    MPROPERTY()
    FColor HueGray = FColor::FromHex(0xC5CAD3);

    /** The blue hue that modules pick for their kinds of things */
    MPROPERTY()
    FColor HueBlue = FColor::FromHex(0x86A9F4);

    /** The steel hue that modules pick for their kinds of things */
    MPROPERTY()
    FColor HueSteel = FColor::FromHex(0x9FB8D8);

    /** The cyan hue that modules pick for their kinds of things */
    MPROPERTY()
    FColor HueCyan = FColor::FromHex(0x8FD3E0);

    /** The teal hue that modules pick for their kinds of things */
    MPROPERTY()
    FColor HueTeal = FColor::FromHex(0x7FD1B9);

    /** The mint hue that modules pick for their kinds of things */
    MPROPERTY()
    FColor HueMint = FColor::FromHex(0x7DCB9A);

    /** The green hue that modules pick for their kinds of things */
    MPROPERTY()
    FColor HueGreen = FColor::FromHex(0xA9D18E);

    /** The sand hue that modules pick for their kinds of things */
    MPROPERTY()
    FColor HueSand = FColor::FromHex(0xD9C27E);

    /** The gold hue that modules pick for their kinds of things */
    MPROPERTY()
    FColor HueGold = FColor::FromHex(0xF2CC8F);

    /** The amber hue that modules pick for their kinds of things */
    MPROPERTY()
    FColor HueAmber = FColor::FromHex(0xE6B061);

    /** The orange hue that modules pick for their kinds of things */
    MPROPERTY()
    FColor HueOrange = FColor::FromHex(0xF2A27E);

    /** The pink hue that modules pick for their kinds of things */
    MPROPERTY()
    FColor HuePink = FColor::FromHex(0xE58AB5);

    /** The violet hue that modules pick for their kinds of things */
    MPROPERTY()
    FColor HueViolet = FColor::FromHex(0xC2A6F4);

    /** The X axis in gizmos: forward and depth */
    MPROPERTY()
    FColor AxisX = FColor::FromHex(0xEE6B6B);

    /** The Y axis in gizmos: right */
    MPROPERTY()
    FColor AxisY = FColor::FromHex(0x7DCB7A);

    /** The Z axis in gizmos: up */
    MPROPERTY()
    FColor AxisZ = FColor::FromHex(0x6E9BF5);

    /** The edge of a field that points at something missing, such as a deleted asset */
    MPROPERTY()
    FColor Missing = FColor::FromHex(0xC44FB5);

    /** The text of a field that points at something missing */
    MPROPERTY()
    FColor MissingText = FColor::FromHex(0xF09BE4);

    /** Chips and tags with plain text: background */
    MPROPERTY()
    FColor ChipNeutral = FColor::FromHex(0x2A2F39);

    /** Chips and tags with plain text: text */
    MPROPERTY()
    FColor ChipNeutralText = FColor::FromHex(0xC5CAD3);

    /** Chips and tags with quiet text, such as counts: background */
    MPROPERTY()
    FColor ChipMuted = FColor::FromHex(0x20242C);

    /** Chips and tags with quiet text: text */
    MPROPERTY()
    FColor ChipMutedText = FColor::FromHex(0xA0A7B4);

    /** Accent chips, such as "You" or "Next": background */
    MPROPERTY()
    FColor ChipAccent = FColor::FromHex(0x1D2740);

    /** Accent chips: text */
    MPROPERTY()
    FColor ChipAccentText = FColor::FromHex(0xA9C2F8);

    /** Success chips, such as "Built": background */
    MPROPERTY()
    FColor ChipOk = FColor::FromHex(0x16301F);

    /** Success chips: text */
    MPROPERTY()
    FColor ChipOkText = FColor::FromHex(0x8FDCAB);

    /** Warning chips, such as "Playing" or "Folder not found": background */
    MPROPERTY()
    FColor ChipWarning = FColor::FromHex(0x3A2E14);

    /** Warning chips: text */
    MPROPERTY()
    FColor ChipWarningText = FColor::FromHex(0xF2CC8F);

    /** Error chips, such as "Build failed": background */
    MPROPERTY()
    FColor ChipError = FColor::FromHex(0x3A1A1E);

    /** Error chips: text */
    MPROPERTY()
    FColor ChipErrorText = FColor::FromHex(0xF5A3AA);

    /** Chips of special things, such as an agent's work: background */
    MPROPERTY()
    FColor ChipSpecial = FColor::FromHex(0x2A2440);

    /** Chips of special things: text */
    MPROPERTY()
    FColor ChipSpecialText = FColor::FromHex(0xC2B0F4);

    /** Command, code and command-line chips: background */
    MPROPERTY()
    FColor ChipCode = FColor::FromHex(0x15292E);

    /** Command, code and command-line chips: text */
    MPROPERTY()
    FColor ChipCodeText = FColor::FromHex(0x8FD3E0);
};

// Sizes of the UI, in pixels before display scaling. Text sizes are em sizes, as in
// design tools: 12 px Inter is the body text. Each is a property, so tools find a size by its name
struct FUIMetrics final
{
    /** Space between the edge of a panel and its content */
    MPROPERTY()
    FVector2 WindowPadding{8.0f, 6.0f};

    /** Space inside buttons and fields, around their text */
    MPROPERTY()
    FVector2 FramePadding{6.0f, 3.0f};

    /** Space between widgets */
    MPROPERTY()
    FVector2 ItemSpacing{6.0f, 4.0f};

    /** Space inside table cells */
    MPROPERTY()
    FVector2 CellPadding{6.0f, 1.0f};

    /** Space between groups of widgets, so panels never feel crammed */
    MPROPERTY()
    float GroupSpacing = 10.0f;

    /** Corner radius of buttons, fields and tabs */
    MPROPERTY()
    float Rounding = 3.0f;

    /** Width of scroll bars */
    MPROPERTY()
    float ScrollbarSize = 10.0f;

    /** Height of a tree, table or property row */
    MPROPERTY()
    float RowHeight = 22.0f;

    /** Body text size */
    MPROPERTY()
    float TextSize = 12.0f;

    /** Monospace text size, for paths, ids, commands and logs */
    MPROPERTY()
    float MonoSize = 11.0f;

    /** Dialog title size */
    MPROPERTY()
    float TitleSize = 16.0f;

    /** Section label size, for labels written in capitals */
    MPROPERTY()
    float SectionSize = 10.0f;

    /** Small text size, for notes, tags and table headers */
    MPROPERTY()
    float SmallSize = 11.0f;

    /** Small monospace text size, for states and keys beside other text */
    MPROPERTY()
    float MonoSmallSize = 10.5f;
};

// The look of the UI: colors, sizes and the user's scale
//
//     FUIStyle Style = FUIStyles::Make(EUIDensity::Comfortable, 1.25f);
//     Application.GetUI().SetStyle(Style);
struct FUIStyle final
{
    /** The colors */
    FUIColors Colors;

    /** The sizes */
    FUIMetrics Metrics;

    /** The density that Metrics follow */
    EUIDensity Density = EUIDensity::Compact;

    /** The user's UI scale on top of the display scale, such as 1, 1.25 or 1.5 */
    float Scale = 1.0f;
};
