#pragma once

#include "Core/CoreMinimal.h"
#include "UI/Libraries/LUIStylesLibrary.h"
#include "UI/Objects/MUIScopes.h"
#include "UI/Types/FUIColumn.h"
#include "UI/Types/FUIDragFloat.h"
#include "UI/Types/FUIDrop.h"
#include "UI/Types/FUISite.h"
#include "UI/Types/FUITextArea.h"
#include "UI/Types/FUITool.h"
#include "UI/Types/FUIValueField.h"
#include "UI/Types/UITypes.h"

// The UI layer's immediate-mode widgets, called each frame
class LUILibrary final
{
public: // Functions
    LUILibrary() = delete;

    // Text

    /** Draws a line of text in the color of Tone */
    static void Text(FStringView Text, EUITone Tone = EUITone::Normal, FUISite Site = FUISite::Here());

    /** Draws text that wraps at the edge of the panel */
    static void TextWrapped(FStringView Text, EUITone Tone = EUITone::Normal, FUISite Site = FUISite::Here());

    /** Draws text in the monospace font, for paths, ids and commands */
    static void TextMono(FStringView Text, EUITone Tone = EUITone::Normal, FUISite Site = FUISite::Here());

    /** Draws text in the font Font */
    static void TextInFont(FStringView Text, EUIFont Font, EUITone Tone = EUITone::Normal, FUISite Site = FUISite::Here());

    /** Draws clickable text; true in the frame it is clicked */
    [[nodiscard]] static bool Link(FStringView Text, EUIFont Font = EUIFont::MonoSmall, FUISite Site = FUISite::Here());

    /** Moves the next widget, Width pixels wide, to the right edge of the space left */
    static void AlignRight(float Width);

    /** Moves the next widget, Width pixels wide, to the middle of the space left on this line */
    static void AlignCenter(float Width);

    /** Moves the next widget, Height pixels tall, to the vertical middle of where it sits */
    static void AlignMiddle(float Height);

    /** Begins widgets stacked and kept vertically centered like AlignMiddle */
    static void BeginMiddle(FStringView Id);

    /** Ends BeginMiddle */
    static void EndMiddle(FStringView Id);

    /** Starts a group of widgets drawn in a frame, such as play controls */
    static void BeginFramedGroup();

    /** Ends BeginFramedGroup, filling the frame with Fill and outlining it with Border */
    static void EndFramedGroup(FColor Fill, FColor Border);

    /** Lines the text of this line up with the fields and buttons beside it */
    static void AlignToFields();

    /** Draws text cut to Width pixels, ending in "…" when it does not fit */
    static void TextClipped(FStringView Text, float Width, EUITone Tone = EUITone::Normal, FUISite Site = FUISite::Here());

    /** Moves the following widgets Width pixels to the right, until Unindent */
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
    static void Icon(FUIIcon Icon, EUITone Tone = EUITone::Muted);

    /** Draws an icon in Color, for colors that say what a thing is */
    static void Icon(FUIIcon Icon, FColor Color);

    /** Draws an icon and a message in the color of Tone, wrapping at the edge of the panel */
    static void Message(EUITone Tone, FStringView Text);

    /** Draws a small rounded label, such as a status */
    static void Badge(FStringView Text, EUITone Tone, FUISite Site = FUISite::Here());

    /** Draws a toggle chip in Color, outlined while off and filled while on */
    [[nodiscard]] static bool ToggleChip(FStringView Id, FStringView Label, FColor Color, bool bOn);

    /** Draws a small squared tag, such as "plugin", "step 6" or "Cheat", in the colors of Tone */
    static void Tag(FStringView Text, EUITone Tone);

    /** Draws a texture Size pixels large, such as a viewport picture */
    static void Image(uint64 TextureId, FVector2 Size);

    /** Draws a small square of Color on the text line, such as the color key of a timer */
    static void Swatch(FColor Color);

    /** Draws a small round dot of Color on the text line, such as the state of an item */
    static void Dot(FColor Color);

    /** Draws a square with initials, as a placeholder picture for a project or an asset */
    static void InitialsTile(FStringView Initials, FColor Color, float Size);

    /** Draws a selectable card with a title and wrapped description */
    [[nodiscard]] static bool Card(FStringView Id, FStringView Title, FStringView Description, bool bSelected, float Width = 0.0f);

    // Buttons

    /** Draws a button with an optional icon. True in the frame it is pressed */
    [[nodiscard]] static bool Button(FStringView Label, EUIButton Type = EUIButton::Secondary, FUIIcon Icon = EUIIcon::None, FUISite Site = FUISite::Here());

    /** Draws a quiet toolbar button with icon and optional label in Tone's color */
    [[nodiscard]] static bool ToolButton(FStringView Label, FUIIcon Icon, EUITone Tone = EUITone::Normal, float MinWidth = 0.0f, FUISite Site = FUISite::Here());

    /** Draws a button filling the panel width less Reserve pixels */
    [[nodiscard]] static bool WideButton(FStringView Label, EUIButton Type = EUIButton::Secondary, FUIIcon Icon = EUIIcon::None, float Reserve = 0.0f, FUISite Site = FUISite::Here());

    /** Draws a square icon button with a tooltip. True in the frame it is pressed */
    [[nodiscard]] static bool IconButton(FUIIcon Icon, FStringView Tooltip, EUIButton Type = EUIButton::Ghost, FUISite Site = FUISite::Here());

    /** Draws a quiet square icon button whose icon has IconColor. True in the frame it is pressed */
    [[nodiscard]] static bool IconButton(FUIIcon Icon, FStringView Tooltip, FColor IconColor, FUISite Site = FUISite::Here());

    /** Draws an entry of a sidebar: an icon and a label over the full width */
    [[nodiscard]] static bool NavItem(FUIIcon Icon, FStringView Label, bool bSelected);

    // Fields

    /** Draws a checkbox. True in the frame the value changes */
    static bool Checkbox(FStringView Label, bool& bValue, FUISite Site = FUISite::Here());

    /** Draws an on/off switch. True in the frame the value changes */
    static bool Switch(FStringView Label, bool& bValue, FUISite Site = FUISite::Here());

    /** Draws options side by side with one selected */
    static bool Segmented(FStringView Id, TArrayView<const FStringView> Options, int32& Selected, TArrayView<const FStringView> Tooltips = {}, float Width = 0.0f,
        FUISite Site = FUISite::Here());

    /** Draws a square button with an icon alone for each of Shown, in as many rows as they need, or in one on a bar. The
     * name shows under the mouse. The place of the one that was pressed in this frame, or IndexNone */
    [[nodiscard]] static int32 Tools(
        FStringView Id, TArrayView<const FUITool> Shown, bool bOnBar = false, FUISite Site = FUISite::Here());

    /** The width of a segmented control with Options, in pixels */
    [[nodiscard]] static float GetSegmentedWidth(TArrayView<const FStringView> Options);

    /** Draws a text field that writes each letter, such as for a search, in Tone's color */
    static bool TextField(FStringView Id, FString& Value, FStringView Hint = "", EUIFont Font = EUIFont::Text, EUITone Tone = EUITone::Normal, FUISite Site = FUISite::Here());

    /** Draws a field for a text of several lines, which wraps, grows with its text and writes each letter. True in the frame the text changes */
    static bool TextArea(FStringView Id, FString& Value, const FUITextArea& Options = FUITextArea(), FUISite Site = FUISite::Here());

    /** Draws a frameless command field in Font; reports Enter and Escape, and with bFocus the cursor goes to the end */
    static EUIFieldEvent CommandField(FStringView Id, FString& Value, FStringView Hint, bool bFocus,
        const TFunction<TOptional<FString>(EUIFieldKey)>& OnKey, EUIFont Font = EUIFont::Mono);

    /** Draws a text field that writes once, on Enter, Tab or a click elsewhere; Escape takes it back */
    static EUIFieldEvent ValueField(
        FStringView Id, FString& Value, const FUIValueField& Options = FUIValueField(), FUISite Site = FUISite::Here());

    /** True when Enter ended the last text field in this frame */
    [[nodiscard]] static bool WasEntered();

    /** Draws a search field with an icon and a clear button. True in the frame the text changes */
    static bool SearchBox(FStringView Id, FString& Text, FStringView Hint = "Search", FUISite Site = FUISite::Here());

    /** Draws a number field: drag to change it, or double-click to type */
    static bool DragFloat(FStringView Id, float& Value, const FUIDragFloat& Options = {}, FUISite Site = FUISite::Here());

    /** Draws a whole-number field changed by dragging or typing */
    static bool DragInt(FStringView Id, int32& Value, int32 Min = INT32_MIN, int32 Max = INT32_MAX, FUISite Site = FUISite::Here());

    /** Draws a color swatch that opens a picker; true in the frame it changes */
    static bool ColorField(FStringView Id, FColor& Value, FUISite Site = FUISite::Here());

    /** Draws a color swatch that opens a picker beside editable "#RRGGBBAA" text */
    static bool ColorHexField(FStringView Id, FColor& Value);

    /** Draws a curve as a small graph Width pixels wide that opens a curve editor */
    static bool CurveField(FStringView Id, struct FCurve& Value, float Width);

    /** Draws a slider from Min to Max in steps of Decimals digits, with the number on it */
    static bool SliderFloat(FStringView Id, float& Value, float Min, float Max, int32 Decimals = 2, bool bShowNumber = true, FUISite Site = FUISite::Here());

    /** Makes the next field Width pixels wide; a negative width leaves that many free */
    static void SetNextWidth(float Width);

    // Layout

    /** Puts the next widget on the same line, Spacing design pixels after the last */
    static void SameLine(float Spacing = -1.0f);

    /** Adds vertical space, in design pixels, or the space between groups of widgets */
    static void Space(float Height = -1.0f);

    /** Draws a horizontal line across the panel */
    static void Separator();

    /** Starts a block of widgets that SameLine treats as one widget; call EndGroup after it */
    static void BeginGroup();

    /** Ends BeginGroup */
    static void EndGroup();

    /** Starts a region of Size pixels that scrolls when content is taller */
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

    /** The top-left corner in pixels of the area between docked panels */
    [[nodiscard]] static FVector2 GetCentralPosition();

    /** The size of the area between the docked panels, in pixels. The work area while no panels show */
    [[nodiscard]] static FVector2 GetCentralSize();

    /** The corner and the size in pixels of what shows the game: a panel in the editor, or else the central area. False while
     * its panel is hidden */
    [[nodiscard]] static bool GetGameArea(FVector2& OutPosition, FVector2& OutSize);

    /** Says that a panel shows the game in this frame, from Position on and as large as Size, in pixels */
    static void SetGameArea(FVector2 Position, FVector2 Size);

    /** The size of the whole window, in pixels */
    [[nodiscard]] static FVector2 GetDisplaySize();

    /** The window's drawable pixels for each UI pixel, on each axis */
    [[nodiscard]] static FVector2 GetPixelScale();

    /** The width of a Button with Label and Icon, in pixels, for laying out a row of buttons */
    [[nodiscard]] static float GetButtonWidth(FStringView Label, FUIIcon Icon = EUIIcon::None);

    /** The space between two widgets, in pixels */
    [[nodiscard]] static FVector2 GetItemSpacing();

    /** How many window pixels one UI pixel covers, such as 2 at 200 % */
    [[nodiscard]] static float GetPixelDensity();

    /** The height of a field or a button in Font, in pixels */
    [[nodiscard]] static float GetFieldHeight(EUIFont Font = EUIFont::Text);

    /** The scaled space between a panel's edges and content */
    [[nodiscard]] static float GetPanelMargin();

    /** Starts a floating panel with a movable, closable, dockable title bar */
    [[nodiscard]] static bool BeginWindow(FStringView Title, bool* bOpen = nullptr, FUISite Site = FUISite::Here());

    /** Ends BeginWindow */
    static void EndWindow();

    /** Fills the main window with a title-less panel for all-UI applications */
    static void BeginFullWindow(FStringView Id, EUISurface Surface = EUISurface::Base, FUISite Site = FUISite::Here());

    /** Ends BeginFullWindow */
    static void EndFullWindow();

    /** Starts a title-less window at a fixed place drawn as Type */
    static void BeginOverlay(FStringView Id, FVector2 Position, FVector2 Size, EUIOverlay Type, bool bInteractive,
        FUISite Site = FUISite::Here());

    /** Ends BeginOverlay */
    static void EndOverlay();

    /** Starts a padded, bordered region of Size pixels; call EndPanel after it */
    static void BeginPanel(FStringView Id, FVector2 Size, EUISurface Surface = EUISurface::Panel, bool bBorder = true, FUISite Site = FUISite::Here());

    /** Ends BeginPanel */
    static void EndPanel();

    /** Draws the title strip of a panel, with an optional detail on the right */
    static void PanelHeader(FStringView Title, FStringView Detail = "");

    // Tables, lists and properties

    /** Starts a striped table; when true, fill it, then call EndTable. With Sort a click on a header changes it */
    [[nodiscard]] static bool BeginTable(
        FStringView Id, TArrayView<const FUIColumn> Columns, float Height = 0.0f, bool bShowHeader = true, struct FUITableSort* Sort = nullptr, FUISite Site = FUISite::Here());

    /** The height of a table that shows Rows rows of one line each without scrolling, in pixels */
    [[nodiscard]] static float GetTableHeight(int32 Rows, bool bShowHeader = true);

    /** Starts the next table row, Height pixels before scaling */
    static void TableRow(float Height = 0.0f);

    /** False while the row TableRow began is scrolled out of view, so its cells may stay empty */
    [[nodiscard]] static bool IsRowVisible();

    /** Draws a faint line per level down the row, Step pixels apart */
    static void IndentGuides(int32 Depth, float Step);

    /** A draggable bar between side-by-side areas that changes Size within Min and Max */
    [[nodiscard]] static bool Splitter(FStringView Id, float& Size, float Min, float Max, float Height, bool bShrinksRight = false);

    /** Marks the row as changed or unsaved with a blue dot over its left edge */
    static void MarkRowChanged();

    /** Moves to the next cell of the row; a cell may stay empty */
    static void TableColumn();

    /** Makes the whole current row selectable; true in the frame it is clicked */
    [[nodiscard]] static bool SelectableRow(FStringView Id, bool bSelected, float Height = 0.0f, FUISite Site = FUISite::Here());

    /** True while the mouse is over the table row being drawn, or over a widget in it */
    [[nodiscard]] static bool IsRowHovered();

    /** Ends BeginTable */
    static void EndTable();

    /** True when the last widget was double-clicked in this frame */
    [[nodiscard]] static bool WasDoubleClicked();

    /** True while the mouse is over the last widget */
    [[nodiscard]] static bool IsHovered();

    /** True while the last widget is held or typed into, such as a text field with the cursor in it */
    [[nodiscard]] static bool IsHeld();

    /** True while a widget is held or typed into, such as a number being dragged */
    [[nodiscard]] static bool IsAnyItemActive();

    /** True while the held field has changed its value, such as a number being dragged */
    [[nodiscard]] static bool IsFieldChanging();

    /** True from a mouse press over the panel being drawn until its release */
    [[nodiscard]] static bool IsPanelPressed();

    /** True while Ctrl is held, such as for a click that adds to a selection */
    [[nodiscard]] static bool IsCtrlDown();

    /** True while Shift is held, such as for a click that selects a range */
    [[nodiscard]] static bool IsShiftDown();

    /** True while Alt is held, such as for a drag that orbits a view */
    [[nodiscard]] static bool IsAltDown();

    /** True while the key Key names is held, with any modifiers, such as "W" */
    [[nodiscard]] static bool IsKeyDown(FStringView Key);

    /** True while the UI keeps the keyboard; false while keys go to the program */
    [[nodiscard]] static bool WantsKeyboard();

    /** True while the panel being drawn, or a region inside it, has the keyboard focus */
    [[nodiscard]] static bool IsPanelFocused();

    /** True while the region being drawn, or one inside it, has the keyboard focus, and not another part of the panel */
    [[nodiscard]] static bool IsRegionFocused();

    /** True in the frame Shortcut's keys are pressed, such as "Ctrl Shift N" */
    [[nodiscard]] static bool IsShortcutPressed(FStringView Shortcut, bool bWhileTyping = false);

    /** Holds back the command for Shortcut this frame and the next */
    static void HoldShortcut(FStringView Shortcut);

    /** Holds back every shortcut command this frame and the next */
    static void HoldShortcuts();

    /** True when the command for Shortcut, or every shortcut, was held back this frame or last */
    [[nodiscard]] static bool IsShortcutHeld(FStringView Shortcut);

    /** The first command of Commands pressed this frame and runnable; null when none */
    [[nodiscard]] static const struct FCommandDesc* FindPressedCommand(const class MCommandRegistry& Commands, TArrayView<const FString> Categories = {});

    /** Gives the keyboard to the next widget, such as the search field of a dialog that just opened */
    static void FocusNext();

    /** Scrolls the panel just enough to show the last widget, such as a row chosen with the arrow keys */
    static void KeepLastVisible();

    /** Scrolls the panel to put the last widget in its middle unless it already shows */
    static void RevealLast();

    /** Starts a striped property grid, labels left and values right */
    [[nodiscard]] static bool BeginProperties(FStringView Id, FUISite Site = FUISite::Here());

    /** Starts a property row with Label. The next widget goes in the value column */
    static void Property(FStringView Label, FUISite Site = FUISite::Here());

    /** Starts a property row whose label has a leading dot, brighter when bChanged */
    static void Property(FStringView Label, bool bChanged, FUISite Site = FUISite::Here());

    /** Ends BeginProperties */
    static void EndProperties();

    /** Starts a log of monospace lines, drawn as Type */
    static void BeginLog(FStringView Id, FVector2 Size, EUILog Type = EUILog::Boxed);

    /** Adds one line to the log */
    static void LogLine(FStringView Text, EUITone Tone = EUITone::Normal);

    /** Adds a log line in three columns: quiet time, category and message */
    static void LogEntry(FStringView Time, FStringView Category, FStringView Message, EUITone Tone = EUITone::Normal);

    /** The height of each line of the log being drawn, in whole pixels; a message with line breaks reaches into the lines below */
    [[nodiscard]] static float GetLogLineHeight();

    /** Ends BeginLog; with bFollow, the log stays scrolled to the newest line */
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

    /** Starts the menu bar at the top of the window; true when it is open for menus */
    [[nodiscard]] static bool BeginMainMenuBar(FUISite Site = FUISite::Here());

    /** Ends BeginMainMenuBar */
    static void EndMainMenuBar();

    /** Starts a bar Height pixels tall along the window bottom on Surface */
    [[nodiscard]] static bool BeginBottomBar(FStringView Id, float Height, EUISurface Surface);

    /** Ends BeginBottomBar */
    static void EndBottomBar();

    /** Starts a bar Height pixels tall under the bars above it, on Surface, with no padding */
    [[nodiscard]] static bool BeginTopBar(FStringView Id, float Height, EUISurface Surface);

    /** Ends BeginTopBar */
    static void EndTopBar();

    /** Draws the program's name in bold at the start of the menu bar */
    static void MenuBarBrand(FStringView Name);

    /** Starts a menu. When it returns true, add items, then call EndMenu */
    [[nodiscard]] static bool BeginMenu(FStringView Label, bool bEnabled = true, FUISite Site = FUISite::Here());

    /** Opens the popup menu Id, such as the menu of a ⋯ button */
    static void OpenPopupMenu(FStringView Id);

    /** Starts the popup menu Id while it is open; true when MenuItem calls can follow */
    [[nodiscard]] static bool BeginPopupMenu(FStringView Id, FUISite Site = FUISite::Here());

    /** Draws a button with Icon, Label and an arrow, which opens the menu Id under itself; bOn lights it, such as when a choice other
     * than the usual one is made. True while the menu is open: add items, then call EndPopupMenu */
    [[nodiscard]] static bool BeginMenuButton(FStringView Id, FStringView Label, FUIIcon Icon = EUIIcon::None, FStringView Tooltip = "",
        bool bOn = false, FUISite Site = FUISite::Here());

    /** The width of a menu button, in pixels */
    [[nodiscard]] static float GetMenuButtonWidth(FStringView Label, FUIIcon Icon = EUIIcon::None);

    /** True in the first frame of the popup menu being drawn, so what it lists can be made once */
    [[nodiscard]] static bool IsPopupAppearing();

    /** Ends BeginPopupMenu */
    static void EndPopupMenu();

    /** True while a popup of the panel being drawn is open; what opened it has to be drawn in each frame, or it closes */
    [[nodiscard]] static bool IsPopupOpen();

    /** Closes the popup menu being drawn, such as after a button in it was pressed */
    static void ClosePopup();

    /** Ends BeginMenu */
    static void EndMenu();

    /** Draws a menu item with optional shortcut, check mark, Badge and Icon; true when chosen */
    [[nodiscard]] static bool MenuItem(FStringView Label, FStringView Shortcut = "", bool bChecked = false, bool bEnabled = true,
        FStringView Badge = FStringView(), FUIIcon Icon = EUIIcon::None, FUISite Site = FUISite::Here());

    /** Draws a menu item that switches something on and off, with a box that shows bOn; true when clicked. The menu stays open */
    [[nodiscard]] static bool MenuSwitch(FStringView Label, bool bOn, bool bEnabled = true, FUISite Site = FUISite::Here());

    /** Draws a menu item that is one choice among several, with a circle that is full when bChosen; true when clicked. The menu stays open */
    [[nodiscard]] static bool MenuChoice(FStringView Label, bool bChosen, bool bEnabled = true, FUISite Site = FUISite::Here());

    /** Draws a menu item labeled in Tone's color, such as Error for a destructive action */
    [[nodiscard]] static bool ToneMenuItem(FStringView Label, FStringView Shortcut, EUITone Tone, bool bEnabled = true);

    /** Draws a small heading over the items of a menu that follow it */
    static void MenuSection(FStringView Text);

    /** Draws a row that shows or hides the rows after it in the same menu, with State at its right, such as "2 on". True while they show:
     * add them, then call EndMenuFold. The menu remembers which folds were open */
    [[nodiscard]] static bool BeginMenuFold(FStringView Label, FStringView State = "", FUISite Site = FUISite::Here());

    /** Ends BeginMenuFold */
    static void EndMenuFold();

    /** Draws a check item per registered panel, grouped; a click opens or closes it */
    static void PanelMenuItems();

    /** Draws the items of a Layout menu, such as Default and Reset to Default */
    static void LayoutMenuItems();

    // Feedback

    /** Puts Text on the system clipboard */
    static void CopyToClipboard(FStringView Text);

    /** The text on the system clipboard, or empty */
    [[nodiscard]] static FString GetClipboard();

    /** True in the frame the right button is released over the last widget */
    [[nodiscard]] static bool WasRightClicked();

    /** True in the frame the right button is released while bHovered is true */
    [[nodiscard]] static bool WasRightClicked(bool bHovered);

    /** The keys pressed this frame as a shortcut, such as "Ctrl Shift D" */
    [[nodiscard]] static FString TakePressedShortcut();

    /** True in the frame of a right-click on the panel's empty space, away from its widgets */
    [[nodiscard]] static bool WasBackgroundRightClicked();

    /** Shows Text when the mouse rests on the last widget */
    static void Tooltip(FStringView Text);

    /** Shows Text beside the mouse at once, such as what a drag would do */
    static void MouseText(FStringView Text);

    /** True when the mouse rests on the last widget; draw the tooltip, then EndTooltipPanel */
    [[nodiscard]] static bool BeginTooltipPanel();

    /** Ends a tooltip that BeginTooltipPanel began */
    static void EndTooltipPanel();

    /** True when a drag begins or continues from the last widget carrying Payload as Type */
    [[nodiscard]] static bool BeginDragSource(FStringView Type, FStringView Payload);

    /** Ends what BeginDragSource began */
    static void EndDragSource();

    /** What is dragged onto the last widget of type Type */
    [[nodiscard]] static FUIDrop GetDrop(FStringView Type);

    /** What a drag of the type Type going on now carries; empty while there is none */
    [[nodiscard]] static TOptional<FString> GetDragged(FStringView Type);

    /** Draws a progress bar that fills the width, Fraction from 0 to 1, with text on it */
    static void ProgressBar(float Fraction, FStringView Overlay = "");

    /** Draws a background task row: dot, Text, steps, progress bar and Cancel */
    [[nodiscard]] static EUITaskClick TaskProgress(FStringView Id, FStringView Text, int32 Done, int32 Total, bool bCanCancel, float Width = 0.0f);

    /** Draws the command equal to a UI action, with a copy button */
    static void CommandLine(FStringView Command);

    /** Shows a short message in the corner of the window */
    static void Notify(EUINotify Type, FStringView Text);

    /** Opens the confirm dialog Id. Draw it every frame with ConfirmDialog */
    static void OpenConfirm(FStringView Id);

    /** Draws the confirm dialog Id while it is open, and returns what the user chose */
    [[nodiscard]] static EUIConfirm ConfirmDialog(FStringView Id, FStringView Title, FStringView Text, FStringView ConfirmLabel, EUIButton ConfirmType = EUIButton::Danger);

    /** Starts dialog Id, opened with OpenConfirm; when true, draw it and call EndDialog */
    [[nodiscard]] static bool BeginDialog(FStringView Id, FStringView Title);

    /** True in the frame the close button of the dialog being drawn is pressed; it means Cancel */
    [[nodiscard]] static bool WasDialogClosed();

    /** The width for a dialog's content, in pixels: DialogWidth, or all there is when maximized */
    [[nodiscard]] static float GetDialogWidth();

    /** Starts a dialog like BeginDialog at the window's top, without padding; a click beside it closes it */
    [[nodiscard]] static bool BeginTopDialog(FStringView Id);

    /** Starts a dialog like BeginTopDialog whose Pivot, such as its top right, sits At a point of the window */
    [[nodiscard]] static bool BeginTopDialog(FStringView Id, FVector2 At, FVector2 Pivot);

    /** Ends BeginDialog */
    static void EndDialog();

    /** Closes the dialog being drawn, between BeginDialog and EndDialog */
    static void CloseDialog();

    /** Draws a dialog's last row: key hint, confirm button and Cancel */
    [[nodiscard]] static EUIConfirm DialogButtons(
        FStringView ConfirmLabel, EUIButton ConfirmType = EUIButton::Primary, bool bCanConfirm = true, bool bTakeKeys = true);

    /** The width of a dialog's content, in pixels before scaling */
    static constexpr float DialogWidth = 428.0f;

    /** The text of Icon, to put into a label */
    [[nodiscard]] static FString IconText(FUIIcon Icon);

    /** The look in use, for widgets that draw their own shapes */
    [[nodiscard]] static const FUIStyle& GetStyle();

    /** The widget recorder while the UI inspector records, or null */
#if ENGINE_BUILD_SHIPPING
    [[nodiscard]] static class MUIWidgetRecorder* FindRecording()
    {
        return nullptr;
    }
#else
    [[nodiscard]] static class MUIWidgetRecorder* FindRecording();
#endif

private: // Functions
    /** The ImGui name of dialog Id, with Title on its title bar */
    [[nodiscard]] static FString GetDialogName(FStringView Id, FStringView Title);

    /** Opens the panel of a tooltip beside the mouse */
    static void OpenTooltip();

    /** Draws the text of a tooltip: the first line names what it is about, and the lines after it explain */
    static void DrawTooltipText(FStringView Text);

    // The scopes turn widgets off and on, and switch fonts
    friend class MUIDisabledScope;
    friend class MUIFontScope;
    friend class MUIPlacedScope;

    /** Starts a container Type named Id with screen box Min to Max for the inspector */
    static void BeginRecordedContainer(FStringView Type, FStringView Id, FStringView Tokens, FUISite Site, FVector2 Min, FVector2 Max);

    /** Starts a container Type named Id with the current window's box for the inspector */
    static void BeginRecordedWindow(FStringView Type, FStringView Id, FStringView Tokens, FUISite Site);

    /** Ends BeginRecordedContainer */
    static void EndRecordedContainer();

    /** Draws Text in Font and Color, kept on the middle of a line aligned to fields */
    static void ColoredTextInFont(FStringView Text, EUIFont Font, FColor Color);

    /** Starts drawing text in Font, Scale times as large as the style says */
    static void PushFont(EUIFont Font, float Scale = 1.0f);

    /** Draws the header cell of the table column Label, the Column-th; a click on it changes Sort unless that is null */
    static void DrawTableHeader(FStringView Label, int32 Column, struct FUITableSort* Sort);

    /** Draws a square button of Type with a centered icon and tooltip; true when pressed */
    [[nodiscard]] static bool DrawIconButton(FUIIcon Icon, FStringView Tooltip, EUIButton Type, FColor IconColor);

    /** False before a UI is made, as in the tests of other modules */
    [[nodiscard]] static bool HasContext();

    /** Label with Icon in front of it, or Label alone when Icon is None */
    [[nodiscard]] static FString IconLabel(FUIIcon Icon, FStringView Label);

    /** Ends PushFont */
    static void PopFont();

    /** Makes widgets, their text and their spaces Zoom times as large as usual. A menu or a tooltip that opens keeps its size */
    static void PushZoom(float Zoom);

    /** Ends PushZoom */
    static void PopZoom();

    /** Gives Esc to the last widget Label: restores Value to Before; true when it did */
    static bool TakeBackOnEscape(const FString& Label, int32& Value, int32 Before);
    static bool TakeBackOnEscape(const FString& Label, float& Value, float Before);
    static bool TakeBackOnEscape(const FString& Label, FColor& Value, FColor Before);

    /** Shows why the text typed in the last field cannot be its value */
    static void DrawFieldProblem(FStringView Problem);

    /** The ImGui key that Name names in a shortcut, or 0 when none */
    [[nodiscard]] static int32 FindKey(FStringView Name);

    /** Starts a disabled block */
    static void BeginDisabled(bool bDisabled);

    /** Ends a disabled block */
    static void EndDisabled();
};
