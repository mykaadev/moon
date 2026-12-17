#pragma once

#include "CoreMinimal.h"
#include "UI/Data/FUIColumn.h"
#include "UI/Data/FUIDragFloat.h"
#include "UI/Data/FUIDrop.h"
#include "UI/Data/FUISite.h"
#include "UI/Library/FUIStyles.h"
#include "UI/UITypes.h"
#include "UI/Widgets/SUIScopes.h"

// The widgets of the UI layer. Every tool, the editor and debug panels draw with them, so
// they all look and behave the same. Widgets are immediate mode: call them each frame in
// OnUpdate, and a widget that changes a value returns true in that frame
//
//     if (SUI::Button("Build & Run", EUIButton::Primary, EUIIcon::Play)) { Build(); }
//     SUI::Checkbox("Show colliders", bShowColliders);
//     FUIDragFloat SpeedOptions;
//     SpeedOptions.Min = 0.0f;
//     SpeedOptions.Unit = "cm/s";
//     SUI::DragFloat("Speed", Speed, SpeedOptions);
//
// Spacings and the fixed sizes of widgets are in design pixels, which the UI scales for
// the display. Sizes of regions (panels, logs, cards, field widths) are in screen pixels,
// usually computed from GetAvailableSize() and Scaled(). Labels are the visible text and
// also the identity of a widget in its panel: two widgets with the same label in one panel
// need "Label##Unique" to tell them apart
class SUI final
{
public: // Functions
    SUI() = delete;

    // Text

    /** Draws a line of text in the color of Tone */
    static void Text(FStringView Text, EUITone Tone = EUITone::Normal, FUISite Site = FUISite::Here());

    /** Draws text that wraps at the edge of the panel */
    static void TextWrapped(FStringView Text, EUITone Tone = EUITone::Normal, FUISite Site = FUISite::Here());

    /** Draws text in the monospace font, for paths, ids and commands */
    static void TextMono(FStringView Text, EUITone Tone = EUITone::Normal, FUISite Site = FUISite::Here());

    /** Draws text in the font Font */
    static void TextInFont(FStringView Text, EUIFont Font, EUITone Tone = EUITone::Normal, FUISite Site = FUISite::Here());

    /** Draws text that acts when clicked, such as a line of code to open; it is underlined under the mouse. True in the frame it is clicked */
    [[nodiscard]] static bool Link(FStringView Text, EUIFont Font = EUIFont::MonoSmall, FUISite Site = FUISite::Here());

    /** Moves the next widget, Width pixels wide, to the right edge of the space left on this line or in this table cell */
    static void AlignRight(float Width);

    /** Moves the next widget, Width pixels wide, to the middle of the space left on this line */
    static void AlignCenter(float Width);

    /** Moves the next widget, Height pixels tall, to the vertical middle of where it sits: the bar in a menu bar, the row in a table, a field's height elsewhere. Text that follows on the line sits as a field's label does */
    static void AlignMiddle(float Height);

    /** Begins widgets stacked one under another, such as a name over a path, kept in the vertical middle of where they sit as AlignMiddle places one widget; ends with EndMiddle and the same Id. The stack's height is measured each frame, so a new stack settles after its first frame */
    static void BeginMiddle(FStringView Id);

    /** Ends BeginMiddle */
    static void EndMiddle(FStringView Id);

    /** Starts a group of widgets drawn in a frame, such as play controls. Call EndFramedGroup after it; groups do not nest */
    static void BeginFramedGroup();

    /** Ends BeginFramedGroup, filling the frame with Fill behind the widgets and outlining it with Border */
    static void EndFramedGroup(FColor Fill, FColor Border);

    /** Lines the text of this line up with the fields and buttons beside it */
    static void AlignToFields();

    /** Draws text cut to Width pixels, ending in "…" when it does not fit; the whole text shows as a tooltip then */
    static void TextClipped(FStringView Text, float Width, EUITone Tone = EUITone::Normal, FUISite Site = FUISite::Here());

    /** Moves the following widgets Width pixels to the right, until Unindent; a width of 0 moves nothing */
    static void Indent(float Width);

    /** Ends Indent */
    static void Unindent(float Width);

    /** Draws a dialog title */
    static void Title(FStringView Text, FUISite Site = FUISite::Here());

    /** Draws a panel title or a header in semibold text */
    static void Heading(FStringView Text, FUISite Site = FUISite::Here());

    /** Draws a small section label in capitals, such as "TOOLCHAIN" */
    static void SectionLabel(FStringView Text, FUISite Site = FUISite::Here());

    /** Draws an icon in the color of Tone */
    static void Icon(EUIIcon Icon, EUITone Tone = EUITone::Muted);

    /** Draws an icon in Color, for colors that say what a thing is, such as a folder or a type of asset */
    static void Icon(EUIIcon Icon, FColor Color);

    /** Draws an icon and a message in the color of Tone, wrapping at the edge of the panel */
    static void Message(EUITone Tone, FStringView Text);

    /** Draws a small rounded label, such as a status */
    static void Badge(FStringView Text, EUITone Tone, FUISite Site = FUISite::Here());

    /** Draws a chip that turns on and off, in Color: its border and text in Color while off, filled with Color while on, as a filter. True in the frame it is clicked */
    [[nodiscard]] static bool ToggleChip(FStringView Id, FStringView Label, FColor Color, bool bOn);

    /** Draws a small squared tag, such as "plugin", "step 6" or "Cheat", in the colors of Tone */
    static void Tag(FStringView Text, EUITone Tone);

    /** Draws a small squared tag inside the right end of the last widget, such as "step 6" on a button */
    static void TagOnLastItem(FStringView Text, EUITone Tone);

    /** Draws a texture Size pixels large, such as the picture of a viewport; TextureId comes from the renderer's texture, as MTexture::GetUITextureId */
    static void Image(uint64 TextureId, FVector2 Size);

    /** Draws a small square of Color on the text line, such as the color key of a timer */
    static void Swatch(FColor Color);

    /** Draws a small round dot of Color on the text line, such as the state of an item */
    static void Dot(FColor Color);

    /** Draws a square with initials, as a placeholder picture for a project or an asset */
    static void InitialsTile(FStringView Initials, FColor Color, float Size);

    /** Draws a selectable card with a title and a wrapped description, Width pixels wide (0 fills the width). True in the frame it is clicked */
    [[nodiscard]] static bool Card(FStringView Id, FStringView Title, FStringView Description, bool bSelected, float Width = 0.0f);

    // Buttons

    /** Draws a button with an optional icon. True in the frame it is pressed */
    [[nodiscard]] static bool Button(FStringView Label, EUIButton Type = EUIButton::Secondary, EUIIcon Icon = EUIIcon::None, FUISite Site = FUISite::Here());

    /** Draws a quiet toolbar button with an icon and an optional label, both in the color of Tone, at least MinWidth pixels wide. True in the frame it is pressed */
    [[nodiscard]] static bool ToolButton(FStringView Label, EUIIcon Icon, EUITone Tone = EUITone::Normal, float MinWidth = 0.0f, FUISite Site = FUISite::Here());

    /** Draws a button that fills the width of the panel, less Reserve pixels left for widgets after it on the line. True in the frame it is pressed */
    [[nodiscard]] static bool WideButton(FStringView Label, EUIButton Type = EUIButton::Secondary, EUIIcon Icon = EUIIcon::None, float Reserve = 0.0f, FUISite Site = FUISite::Here());

    /** Draws a square icon button with a tooltip. True in the frame it is pressed */
    [[nodiscard]] static bool IconButton(EUIIcon Icon, FStringView Tooltip, EUIButton Type = EUIButton::Ghost, FUISite Site = FUISite::Here());

    /** Draws a quiet square icon button whose icon has IconColor. True in the frame it is pressed */
    [[nodiscard]] static bool IconButton(EUIIcon Icon, FStringView Tooltip, FColor IconColor, FUISite Site = FUISite::Here());

    /** Draws an entry of a sidebar: an icon and a label over the full width. True in the frame it is pressed */
    [[nodiscard]] static bool NavItem(EUIIcon Icon, FStringView Label, bool bSelected);

    // Fields

    /** Draws a checkbox. True in the frame the value changes */
    static bool Checkbox(FStringView Label, bool& bValue, FUISite Site = FUISite::Here());

    /** Draws an on/off switch. True in the frame the value changes */
    static bool Switch(FStringView Label, bool& bValue, FUISite Site = FUISite::Here());

    /** Draws options side by side, one of them selected. Tooltips, when given, has one entry per option. With a Width in pixels, the options share it equally. True in the frame the selection changes */
    static bool Segmented(FStringView Id, TArrayView<const FStringView> Options, int32& Selected, TArrayView<const FStringView> Tooltips = {}, float Width = 0.0f,
        FUISite Site = FUISite::Here());

    /** The width of a segmented control with Options, in pixels */
    [[nodiscard]] static float GetSegmentedWidth(TArrayView<const FStringView> Options);

    /** Draws a one-line text field that fills the given width, its text in the color of Tone; an Error tone also colors its border. True in the frame the text changes */
    static bool TextField(FStringView Id, FString& Value, FStringView Hint = "", EUIFont Font = EUIFont::Text, EUITone Tone = EUITone::Normal, FUISite Site = FUISite::Here());

    /** Draws a one-line field for typed commands, in the monospace font and without a frame. Reports Enter and Escape. OnKey gets Tab, Up and Down, and returns the text to put in the field, or nothing to leave it. With bFocus, the field takes the keyboard */
    static EUIFieldEvent CommandField(FStringView Id, FString& Value, FStringView Hint, bool bFocus, const TFunction<TOptional<FString>(EUIFieldKey)>& OnKey);

    /** Draws a field for renaming in place, as wide as SetNextWidth says, its text selected when bFocus gives it the keyboard. Submitted on Enter or when it loses the keyboard, Cancelled on Escape */
    static EUIFieldEvent RenameField(FStringView Id, FString& Value, bool bFocus);

    /** Draws a search field with an icon and a clear button. True in the frame the text changes */
    static bool SearchBox(FStringView Id, FString& Text, FStringView Hint = "Search", FUISite Site = FUISite::Here());

    /** Draws a number field: drag to change it, or double-click to type. True in the frame the value changes */
    static bool DragFloat(FStringView Id, float& Value, const FUIDragFloat& Options = {}, FUISite Site = FUISite::Here());

    /** Draws a whole-number field changed by dragging or typing, kept between Min and Max. True in the frame it changes */
    static bool DragInt(FStringView Id, int32& Value, int32 Min = INT32_MIN, int32 Max = INT32_MAX, FUISite Site = FUISite::Here());

    /** Draws a color: a swatch that opens a picker, and the channels as numbers. True in the frame it changes */
    static bool ColorField(FStringView Id, FColor& Value, FUISite Site = FUISite::Here());

    /** Draws a color as a swatch, which opens a picker, and its "#RRGGBBAA" text, which can be typed. True in the frame it changes */
    static bool ColorHexField(FStringView Id, FColor& Value);

    /** Draws a curve as a small graph Width pixels wide, which opens a curve editor: double-click adds a key, a drag moves one, a right-click changes its mode or deletes it. True in the frame the curve changes */
    static bool CurveField(FStringView Id, struct FCurve& Value, float Width);

    /** Draws a slider from Min to Max with the value on it, Decimals digits after the point. True in the frame it changes */
    static bool SliderFloat(FStringView Id, float& Value, float Min, float Max, int32 Decimals = 2, FUISite Site = FUISite::Here());

    /** Makes the next field Width pixels wide; a negative width leaves that many pixels free on the right */
    static void SetNextWidth(float Width);

    // Layout

    /** Puts the next widget on the same line, Spacing design pixels after the last one, or the default spacing */
    static void SameLine(float Spacing = -1.0f);

    /** Adds vertical space, in design pixels, or the space between groups of widgets */
    static void Space(float Height = -1.0f);

    /** Draws a horizontal line across the panel */
    static void Separator();

    /** Starts a block of widgets that SameLine treats as one widget, such as a name above a path beside a picture. Call EndGroup after it */
    static void BeginGroup();

    /** Ends BeginGroup */
    static void EndGroup();

    /** Starts a region of its own, Size pixels big, that scrolls when its content is taller; 0 fills the room left on that axis. Call EndRegion in every case */
    static void BeginRegion(FStringView Id, FVector2 Size, bool bBorder = false, FUISite Site = FUISite::Here());

    /** Ends the region */
    static void EndRegion();

    /** The free space left in the panel, in pixels */
    [[nodiscard]] static FVector2 GetAvailableSize();

    /** Pixels for Size design pixels */
    [[nodiscard]] static float Scaled(float Size);

    /** The width of Text in the current font, in pixels */
    [[nodiscard]] static float MeasureText(FStringView Text);

    /** The width of Text in Font, in pixels */
    [[nodiscard]] static float MeasureText(FStringView Text, EUIFont Font);

    /** The height of Text in the body font when it wraps at Width pixels */
    [[nodiscard]] static float MeasureTextHeight(FStringView Text, float Width);

    /** The height of one line of Font, in pixels */
    [[nodiscard]] static float GetLineHeight(EUIFont Font);

    /** The top-left corner of the main window's area below its menu bar, in pixels */
    [[nodiscard]] static FVector2 GetWorkPosition();

    /** The size of the main window's area below its menu bar, in pixels */
    [[nodiscard]] static FVector2 GetWorkSize();

    /** The top-left corner of the area between the docked panels, where the game shows through, in pixels. The work area while no panels show */
    [[nodiscard]] static FVector2 GetCentralPosition();

    /** The size of the area between the docked panels, in pixels. The work area while no panels show */
    [[nodiscard]] static FVector2 GetCentralSize();

    /** The size of the whole window, in pixels */
    [[nodiscard]] static FVector2 GetDisplaySize();

    /** The window's drawable pixels for each UI pixel, on each axis: 2 on a high-density screen at 200 % */
    [[nodiscard]] static FVector2 GetPixelScale();

    /** The width of a Button with Label and Icon, in pixels, for laying out a row of buttons */
    [[nodiscard]] static float GetButtonWidth(FStringView Label, EUIIcon Icon = EUIIcon::None);

    /** The space between two widgets, in pixels */
    [[nodiscard]] static FVector2 GetItemSpacing();

    /** How many pixels of the window's drawable area one UI pixel covers: 2 on a high-density screen at 200 %. Pictures drawn for the UI, such as a viewport's, are this much larger to stay sharp */
    [[nodiscard]] static float GetPixelDensity();

    /** The height of a field or a button in Font, in pixels */
    [[nodiscard]] static float GetFieldHeight(EUIFont Font = EUIFont::Text);

    /** The space between a panel's edges and its content, already scaled; an edge-to-edge panel indents by it where its content is not a list */
    [[nodiscard]] static float GetPanelMargin();

    /** Starts a floating panel with a title bar, which the user can move, close (when bOpen is given) and dock. Fill it when it returns true; call EndWindow in every case */
    [[nodiscard]] static bool BeginWindow(FStringView Title, bool* bOpen = nullptr, FUISite Site = FUISite::Here());

    /** Ends BeginWindow */
    static void EndWindow();

    /** Fills the main window with a panel without a title bar, for applications whose whole window is UI. Call EndFullWindow after it */
    static void BeginFullWindow(FStringView Id, EUISurface Surface = EUISurface::Base, FUISite Site = FUISite::Here());

    /** Ends BeginFullWindow */
    static void EndFullWindow();

    /** Starts a window without a title bar at a fixed place, such as a console or a stats corner, drawn as Type. Position and Size are in pixels; a width or height of 0 fits the content. Without bInteractive, the mouse passes through it. Call EndOverlay after it */
    static void BeginOverlay(FStringView Id, FVector2 Position, FVector2 Size, EUIOverlay Type, bool bInteractive,
        FUISite Site = FUISite::Here());

    /** Ends BeginOverlay */
    static void EndOverlay();

    /** Starts a region of Size pixels (0 fills the rest) on a surface, with padding and a border. Call EndPanel after it */
    static void BeginPanel(FStringView Id, FVector2 Size, EUISurface Surface = EUISurface::Panel, bool bBorder = true, FUISite Site = FUISite::Here());

    /** Ends BeginPanel */
    static void EndPanel();

    /** Draws the title strip of a panel, with an optional detail on the right */
    static void PanelHeader(FStringView Title, FStringView Detail = "");

    // Tables, lists and properties

    /** Starts a table with striped rows. Height 0 fills the rest of the panel. When it returns true, fill it with TableRow and TableColumn, then call EndTable */
    [[nodiscard]] static bool BeginTable(FStringView Id, TArrayView<const FUIColumn> Columns, float Height = 0.0f, bool bShowHeader = true, FUISite Site = FUISite::Here());

    /** The height of a table that shows Rows rows of one line each without scrolling, in pixels */
    [[nodiscard]] static float GetTableHeight(int32 Rows, bool bShowHeader = true);

    /** Starts the next row of the table, Height pixels tall before scaling, or the style's row height for 0; never less than a field needs */
    static void TableRow(float Height = 0.0f);

    /** Draws a faint line down the current table row for each of Depth levels, Step pixels (before scaling) apart from the cell's left, so a tree's levels show; call it at the start of the indented cell */
    static void IndentGuides(int32 Depth, float Step);

    /** A thin bar between two areas side by side, Height pixels tall, that a drag moves: it changes Size (scaled pixels) by the drag, within Min and Max; bShrinksRight for an area right of the bar, which grows when the bar moves left. True in the frame the drag ends, to keep the new size */
    [[nodiscard]] static bool Splitter(FStringView Id, float& Size, float Min, float Max, float Height, bool bShrinksRight = false);

    /**
     * Marks the row that starts here as changed or not saved: a blue dot over the row's left
     * edge, in the middle of the panel's left margin, so it takes no room and moves nothing.
     * Every changed or unsaved row in every panel shows this one mark, at the same distance
     * from the panel's edge. In a table, the margin takes the row's color; call it after the
     * row's SelectableRow, so the mark lies on top
     */
    static void MarkRowChanged();

    /** Moves to the next cell of the row; a cell may stay empty */
    static void TableColumn();

    /** Makes the whole current row selectable, and stays in its first cell. True in the frame it is clicked */
    [[nodiscard]] static bool SelectableRow(FStringView Id, bool bSelected, float Height = 0.0f, FUISite Site = FUISite::Here());

    /** Ends BeginTable */
    static void EndTable();

    /** True when the last widget was double-clicked in this frame */
    [[nodiscard]] static bool WasDoubleClicked();

    /** True while the mouse is over the last widget */
    [[nodiscard]] static bool IsHovered();

    /** True while a widget is held or typed into, such as a number being dragged */
    [[nodiscard]] static bool IsAnyItemActive();

    /** True while Ctrl is held, such as for a click that adds to a selection */
    [[nodiscard]] static bool IsCtrlDown();

    /** True while Shift is held, such as for a click that selects a range */
    [[nodiscard]] static bool IsShiftDown();

    /** True while Alt is held, such as for a drag that orbits a view */
    [[nodiscard]] static bool IsAltDown();

    /** True while the key that Key names is held, with any modifiers, such as "W" for a view that flies while the mouse holds it. Key is named as in a shortcut */
    [[nodiscard]] static bool IsKeyDown(FStringView Key);

    /** True while the UI keeps the keyboard; false while keys go to the program, such as a game in a panel that passes keys */
    [[nodiscard]] static bool WantsKeyboard();

    /** True while the panel being drawn, or a region inside it, has the keyboard focus, so its own keys apply */
    [[nodiscard]] static bool IsPanelFocused();

    /** True while the mouse is over the UI, or the UI holds it for a drag; false while clicks go to the program */
    [[nodiscard]] static bool WantsMouse();

    /** True in the frame the keys of Shortcut are pressed with exactly its modifiers. Shortcut is the names of the keys with spaces between, modifiers first, such as "Ctrl Shift N", "Del", "F2" or "Alt P". False while a text field has the keyboard, unless bWhileTyping */
    [[nodiscard]] static bool IsShortcutPressed(FStringView Shortcut, bool bWhileTyping = false);

    /** Holds back the command whose keys are Shortcut for this frame and the next, such as Esc while a panel reads it itself; call it each frame */
    static void HoldShortcut(FStringView Shortcut);

    /** Holds back the commands of every shortcut for this frame and the next, such as while the viewport flies with W, A, S and D; call it each frame the keys belong to something else */
    static void HoldShortcuts();

    /** True when something held back the command whose keys are Shortcut, or every shortcut, in this frame or the last */
    [[nodiscard]] static bool IsShortcutHeld(FStringView Shortcut);

    /** The first command of Commands whose keys were pressed this frame, not held back, that can run; with Categories, only a command of one of them. Null when none */
    [[nodiscard]] static const struct FCommandDesc* FindPressedCommand(const class MCommands& Commands, TArrayView<const FString> Categories = {});

    /** Gives the keyboard to the next widget, such as the search field of a dialog that just opened */
    static void FocusNext();

    /** Scrolls the panel just enough to show the last widget, such as a row chosen with the arrow keys */
    static void KeepLastVisible();

    /** Scrolls the panel so the last widget sits in its middle, unless all of it shows already, such as a row that the selection reveals */
    static void RevealLast();

    /** Starts a property grid: labels on the left, values on the right, striped rows. When it returns true, fill it with Property, then call EndProperties */
    [[nodiscard]] static bool BeginProperties(FStringView Id, FUISite Site = FUISite::Here());

    /** Starts a property row with Label. The next widget goes in the value column */
    static void Property(FStringView Label, FUISite Site = FUISite::Here());

    /** Starts a property row whose label has a dot before it: in the accent color, and the label brighter, when bChanged; the dot's room stays empty otherwise */
    static void Property(FStringView Label, bool bChanged, FUISite Site = FUISite::Here());

    /** Ends BeginProperties */
    static void EndProperties();

    /** Starts a log of monospace lines, drawn as Type. Call LogLine or LogEntry for each line, then EndLog */
    static void BeginLog(FStringView Id, FVector2 Size, EUILog Type = EUILog::Boxed);

    /** Adds one line to the log */
    static void LogLine(FStringView Text, EUITone Tone = EUITone::Normal);

    /** Adds one line to the log in three columns: a quiet time, the category and the message. Tone colors the category and the message */
    static void LogEntry(FStringView Time, FStringView Category, FStringView Message, EUITone Tone = EUITone::Normal);

    /** Ends BeginLog. With bFollow, the log stays scrolled to the newest line while the user has not scrolled up */
    static void EndLog(bool bFollow);

    /** Starts a row of tabs. When it returns true, add tabs with BeginTab, then call EndTabs */
    [[nodiscard]] static bool BeginTabs(FStringView Id);

    /** Adds a tab. When it returns true, its content follows; call EndTab after it */
    [[nodiscard]] static bool BeginTab(FStringView Label);

    /** Ends BeginTab */
    static void EndTab();

    /** Ends BeginTabs */
    static void EndTabs();

    // Menus

    /** Starts the menu bar at the top of the window. When it returns true, add menus, then call EndMainMenuBar */
    [[nodiscard]] static bool BeginMainMenuBar(FUISite Site = FUISite::Here());

    /** Ends BeginMainMenuBar */
    static void EndMainMenuBar();

    /** Starts a bar Height pixels tall (before scaling) along the bottom of the window, on Surface, such as a status bar or a drawer. The panels' space ends above it. Bars begun earlier in a frame sit lower. Call EndBottomBar in every case; fill it when this returns true */
    [[nodiscard]] static bool BeginBottomBar(FStringView Id, float Height, EUISurface Surface);

    /** Ends BeginBottomBar */
    static void EndBottomBar();

    /** Draws the program's name in bold at the start of the menu bar */
    static void MenuBarBrand(FStringView Name);

    /** Starts a menu. When it returns true, add items, then call EndMenu */
    [[nodiscard]] static bool BeginMenu(FStringView Label, bool bEnabled = true, FUISite Site = FUISite::Here());

    /** Opens the popup menu Id, such as the menu of a ⋯ button. Draw it every frame with BeginPopupMenu */
    static void OpenPopupMenu(FStringView Id);

    /** Starts the popup menu Id while it is open. Add MenuItem calls, then call EndPopupMenu when it returns true */
    [[nodiscard]] static bool BeginPopupMenu(FStringView Id, FUISite Site = FUISite::Here());

    /** Ends BeginPopupMenu */
    static void EndPopupMenu();

    /** Closes the popup menu being drawn, such as after a button in it was pressed */
    static void ClosePopup();

    /** Ends BeginMenu */
    static void EndMenu();

    /**
     * Draws a menu item with an optional shortcut text, check mark and Badge, a small purple tag after the label. True
     * in the frame it is chosen
     */
    [[nodiscard]] static bool MenuItem(FStringView Label, FStringView Shortcut = "", bool bChecked = false, bool bEnabled = true,
        FStringView Badge = FStringView(), FUISite Site = FUISite::Here());

    /** Draws a menu item whose label has the color of Tone, such as Error for a destructive action. True in the frame it is chosen */
    [[nodiscard]] static bool ToneMenuItem(FStringView Label, FStringView Shortcut, EUITone Tone, bool bEnabled = true);

    /** Draws a check item for each registered panel, grouped by panel group. Choosing a closed panel opens it, an open panel behind another tab brings it to the front, and the panel in front closes */
    static void PanelMenuItems();

    /** Draws the items of a Layout menu: Default, the user's saved layouts, Save Layout As and Reset to Default */
    static void LayoutMenuItems();

    // Feedback

    /** Puts Text on the system clipboard */
    static void CopyToClipboard(FStringView Text);

    /** The text on the system clipboard, or empty */
    [[nodiscard]] static FString GetClipboard();

    /** True in the frame the right mouse button is released over the last widget without dragging: a right-click that opens a menu */
    [[nodiscard]] static bool WasRightClicked();

    /** True in the frame the right mouse button is released without dragging while bHovered says the mouse is over
     *  what may be right-clicked */
    [[nodiscard]] static bool WasRightClicked(bool bHovered);

    /** The keys pressed in this frame as a shortcut, such as "Ctrl Shift D", or empty when no key besides Ctrl, Shift and Alt went down */
    [[nodiscard]] static FString TakePressedShortcut();

    /** True in the frame of a right-click on the panel's empty space, away from its widgets */
    [[nodiscard]] static bool WasBackgroundRightClicked();

    /** Shows Text when the mouse rests on the last widget */
    static void Tooltip(FStringView Text);

    /** True when the mouse rests on the last widget: then draw the tooltip's own widgets, such as a picture, and call EndTooltipPanel */
    [[nodiscard]] static bool BeginTooltipPanel();

    /** Ends a tooltip that BeginTooltipPanel began */
    static void EndTooltipPanel();

    /** True when a drag begins or goes on from the last widget, carrying Payload as a Type: then draw what follows the mouse, and call EndDragSource */
    [[nodiscard]] static bool BeginDragSource(FStringView Type, FStringView Payload);

    /** Ends what BeginDragSource began */
    static void EndDragSource();

    /** What is dragged onto the last widget of the type Type, such as an asset onto a folder's row, which it outlines while it is over it */
    [[nodiscard]] static FUIDrop GetDrop(FStringView Type);

    /** What a drag of the type Type going on now carries, wherever the mouse is; empty while there is none */
    [[nodiscard]] static TOptional<FString> GetDragged(FStringView Type);

    /** Draws a progress bar that fills the width, Fraction from 0 to 1, with text on it */
    static void ProgressBar(float Fraction, FStringView Overlay = "");

    /**
     * Draws a background task as one row: a dot, Text, its steps as "Done / Total" in mono when Total is above 0, a thin
     * bar of Done out of Total and Cancel when bCanCancel. The bar fills the row up to Width pixels, and is never shorter
     * than its own minimum; Width 0 draws the shortest row
     */
    [[nodiscard]] static EUITaskClick TaskProgress(FStringView Id, FStringView Text, int32 Done, int32 Total, bool bCanCancel, float Width = 0.0f);

    /** Draws the command that does the same as an action in the UI, with a copy button. Every action that has one shows it */
    static void CommandLine(FStringView Command);

    /** Shows a short message in the corner of the window */
    static void Notify(EUINotify Type, FStringView Text);

    /** Opens the confirm dialog Id. Draw it every frame with ConfirmDialog */
    static void OpenConfirm(FStringView Id);

    /** Draws the confirm dialog Id while it is open, and returns what the user chose */
    [[nodiscard]] static EUIConfirm ConfirmDialog(FStringView Id, FStringView Title, FStringView Text, FStringView ConfirmLabel, EUIButton ConfirmType = EUIButton::Danger);

    /** Starts the dialog Id, opened with OpenConfirm, while it is open. Draw a title, the content, then DialogButtons, and call EndDialog when it returns true */
    [[nodiscard]] static bool BeginDialog(FStringView Id);

    /** Ends BeginDialog */
    static void EndDialog();

    /** Closes the dialog being drawn, between BeginDialog and EndDialog. The key that was pressed reaches nothing else */
    static void CloseDialog();

    /** Draws a dialog's last row: the keys hint, then the confirm button and Cancel on the right. Enter takes the default and Esc cancels. The caller closes the dialog with CloseDialog. Without bTakeKeys, only a click answers, such as while a number is typed whose own keys these are */
    [[nodiscard]] static EUIConfirm DialogButtons(
        FStringView ConfirmLabel, EUIButton ConfirmType = EUIButton::Primary, bool bCanConfirm = true, bool bTakeKeys = true);

    /** The width of a dialog's content, in pixels before scaling */
    static constexpr float DialogWidth = 428.0f;

    /** The text of Icon, to put into a label */
    [[nodiscard]] static FString IconText(EUIIcon Icon);

    /** The look in use, for widgets that draw their own shapes; the default look while no UI runs, as in tests */
    [[nodiscard]] static const FUIStyle& GetStyle();

    /** The widget recorder while the UI inspector records, or null; UI drawn without widgets, such as a game screen, records itself to it */
#if ENGINE_BUILD_SHIPPING
    [[nodiscard]] static class MUIWidgetRecorder* FindRecording()
    {
        return nullptr;
    }
#else
    [[nodiscard]] static class MUIWidgetRecorder* FindRecording();
#endif

private: // Functions
    // The scopes turn widgets off and on, and switch fonts
    friend class SUIDisabledScope;
    friend class SUIFontScope;

    /** Starts a container of Type named Id with the screen box Min to Max for the UI inspector while it records; a box with no size grows to hold its widgets */
    static void BeginRecordedContainer(FStringView Type, FStringView Id, FStringView Tokens, FUISite Site, FVector2 Min, FVector2 Max);

    /** Starts a container of Type named Id with the box of the current window for the UI inspector while it records; a window that is no child window has no parent */
    static void BeginRecordedWindow(FStringView Type, FStringView Id, FStringView Tokens, FUISite Site);

    /** Ends BeginRecordedContainer */
    static void EndRecordedContainer();

    /** Draws Text in Font and Color, kept on the middle of a line aligned to fields */
    static void ColoredTextInFont(FStringView Text, EUIFont Font, FColor Color);

    /** Starts drawing text in Font */
    static void PushFont(EUIFont Font);

    /** Draws a square button of Type with the icon centered in IconColor and a tooltip. True in the frame it is pressed */
    [[nodiscard]] static bool DrawIconButton(EUIIcon Icon, FStringView Tooltip, EUIButton Type, FColor IconColor);

    /** Label with Icon in front of it, or Label alone when Icon is None */
    [[nodiscard]] static FString IconLabel(EUIIcon Icon, FStringView Label);

    /** Ends PushFont */
    static void PopFont();

    /**
     * What Esc does to the widget drawn last, called Label: while it is held, Esc is its own, and gives Value back as it
     * was in the frame that took hold of it, where Before is the value before this frame. True when it did
     */
    static bool TakeBackOnEscape(const FString& Label, int32& Value, int32 Before);
    static bool TakeBackOnEscape(const FString& Label, float& Value, float Before);
    static bool TakeBackOnEscape(const FString& Label, FColor& Value, FColor Before);

    /** The ImGui key that Name names in a shortcut, such as "K", "7", "F2", "Del" or "Esc", or 0 when none */
    [[nodiscard]] static int32 FindKey(FStringView Name);

    /** Starts a disabled block */
    static void BeginDisabled(bool bDisabled);

    /** Ends a disabled block */
    static void EndDisabled();
};
