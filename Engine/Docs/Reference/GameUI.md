# Game UI

A game's screens, such as a HUD, a title screen or a pause menu, are data: a `.widget` file lays a screen out as a tree of anchored widgets, and a `.style` file names the fonts and colors they draw with. The game fills **bindings** each frame (texts, numbers, flags and colors by name) and draws the screen. Buttons make a menu that the keys or a gamepad move through. Outside Shipping builds, a screen reads its files again when they change, so a layout is tuned while the game runs.

```cpp
TResult<TUniquePtr<MWidgetScreen>> Hud = MWidgetScreen::Load(Application.GetAssets(), HudId);

FWidgetBindings Bindings;
Bindings.Texts.Add("Score", FString::Format("{}", Score));   // {Score} in a widget's text
Bindings.Numbers.Add("Oxygen", Oxygen / MaxOxygen);           // fills a bar from 0 to 1
Bindings.Flags.Add("Hit", bHit);                              // Visible = "Hit"
Bindings.Colors.Add("TimeColor", bLate ? Warning : Muted);     // Color = "TimeColor"
Hud.GetValue()->Draw(Renderer, Viewport, Bindings);
```

## How it works

```
.widget + .style ──load──▶ MWidgetScreen: the tree of widgets and their styles
each frame:  the game fills FWidgetBindings ──▶ Draw: lay every widget out on the screen,
             from parent to child, using the bindings ──▶ draw them in file order
```

A screen keeps no state of its own apart from the menu's focus: what it shows each frame comes from the files and that frame's bindings. The game owns the values; the screen only shows them.

| Gives | Costs |
| --- | --- |
| a layout changes without a rebuild, and while the game runs | a name the game never binds is not an error: its text shows as `{Name}`, its flag counts as off, its bar stays empty. Check the screen while it runs |
| the game's code has no positions or colors in it | the whole screen is laid out each frame; fine for HUDs and menus, not for screens with thousands of widgets |
| the same screen fits any window size, by its anchors | sizes are in pixels, so a screen does not grow with the window yet |

## Widget files

A `.widget` file names its styles, then lists its widgets in drawing order; a widget names its parent, which comes before it.

```toml
[Widget]
Styles = "25fe8963-0c6d-4379-9439-cd1d1de73cfb"   # the .style asset

[[Node]]
Name = "OxygenBack"
Anchor = "TopLeft"
Offset = [20, 44]
Size = [260, 14]
Style = "BarBack"

[[Node]]
Name = "OxygenFill"
Kind = "Bar"
Parent = "OxygenBack"
Offset = [2, 2]
Size = [256, 10]
Value = "Oxygen"
Color = "OxygenFill"
```

| Key | Means |
| --- | --- |
| `Name` | the widget's name, which children and the game use |
| `Kind` | `Panel` (a box of its style's background), `Text`, `Bar` (filled from the left by `Value`), `Image`, or `Button` (a text that takes focus in a menu) |
| `Parent` | the widget it sits in; the screen when left out |
| `Anchor`, `Offset` | the corner, edge or middle of the parent it keeps to (`TopLeft`, `Top`, `TopRight`, `Left`, `Center`, `Right`, `BottomLeft`, `Bottom`, `BottomRight`), and how far inward from there in pixels; `Fill` stretches it over the parent, less `Offset` on every side |
| `Size` | its size in pixels; a text or button without a width or height takes its text's |
| `Style` | the style it draws with |
| `Text`, `Align` | its text, where `{Name}` becomes the text bound to Name; `Left`, `Center` or `Right` across its box |
| `Value` | the number, by name, that fills a bar |
| `Visible` | the flag, by name, that shows it, or `!Name` to show it while the flag is off |
| `Color` | the color, by name, that replaces its style's text or fill color |
| `Image` | the texture an image shows |

A mistake fails with the file, the widget and what is allowed, such as `Hud.widget: the widget 'Score': 'Middle' is not a Anchor. Use TopLeft, Top, ...`.

## Style files

```toml
[[Style]]
Name = "Button"
Font = "f421e16c-6008-42ce-b551-ce51e5bc106c"
FontSize = 22
Color = "#A0A7B4FF"
FocusColor = "#F0AC46FF"
FocusBackground = "#181B21DC"
```

A style has a `Font` and `FontSize` in pixels, the text's `Color`, the box's `Background`, a bar's `Fill`, and a focused button's `FocusColor` and `FocusBackground`. Colors are `"#RRGGBB"` or `"#RRGGBBAA"`.

## Menus

`MoveFocus(Step)` moves the focus among the shown buttons, wrapping around; `GetFocusedButton()` names the focused one, for the game to act on when its confirm action fires; `Focus(Name)` sets it; `FindButton(Point)` names the button at a screen point. Moon Miner's Menu context has `MenuUp` and `MenuDown` (the arrows, W and S, the D-pad) and `Start` (Enter, A, Start), which chooses the focused button.

## In code

| Type | Module | Header |
| --- | --- | --- |
| `MWidgetScreen` | Engine | `GameUI/MWidgetScreen.h` |
| `FWidgetTree`, `FWidgetNode` | Engine | `GameUI/Data/FWidgetTree.h` |
| `FWidgetStyleSet`, `FWidgetStyle` | Engine | `GameUI/Data/FWidgetStyleSet.h` |
| `FWidgetFile` | Engine | `GameUI/Library/FWidgetFile.h`: reads the files |
| `FWidgetLayout` | Engine | `GameUI/Library/FWidgetLayout.h`: lays a tree out on a screen, reads bindings |
| `FWidgetBindings`, `FWidgetRect`, the enums | Engine | `GameUI/GameUITypes.h` |

Moon Miner's `Content/UI` holds its HUD, title and game-over screens and its style; its startup data names them under `[UI]`.

## What comes next

The HUD designer board's editor for these files; rows and columns that place their children one after another; screens that scale with the window; mouse hover and clicks in menus; drawing through the [UI layer](UI.md) as the one UI library.
