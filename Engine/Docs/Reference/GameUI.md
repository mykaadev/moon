# Game UI

A game's screens, such as its HUD, title and menus, are **widget** files: a tree of boxes, texts, bars, images and buttons, each anchored to a side of the screen. A **style** file holds their fonts and colors. The game fills in the changing parts, such as the score, and draws the screen each frame. Screens scale with the window, and their buttons work with keys, a gamepad and the mouse.

![Moon Miner's title screen, from Title.widget: texts, key hints and a two-button menu](../Images/Reference-GameUI.png)

## A widget file

```toml
[Widget]
Styles = "25fe8963-0c6d-4379-9439-cd1d1de73cfb"    # MoonMiner.style

[[Node]]
Name = "Score"
Kind = "Text"
Anchor = "TopRight"
Offset = [20, 20]
Style = "Hud"
Text = "SCORE {Score}"

[[Node]]
Name = "OxygenFill"
Kind = "Bar"
Anchor = "TopLeft"
Offset = [20, 44]
Size = [256, 10]
Value = "Oxygen"
Color = "OxygenFill"
```

| Key | Means |
| --- | --- |
| `Kind` | `Panel` (a box that holds others, the default), `Text`, `Bar`, `Image`, `Button` |
| `Anchor` | where it keeps to in its parent: `TopLeft`, `Top`, … `BottomRight`, `Center`, or `Fill` |
| `Offset`, `Size` | how far inward from the anchor, and how big |
| `Parent` | the widget it sits in, by name |
| `Style`, `Align` | its look from the style file; where its text sits: `Left`, `Center`, `Right` |
| `Text` | its text; `{Name}` becomes the text the game binds to Name |
| `Value` | a bar's fill, from 0 to 1, by the name of a bound number |
| `Visible` | shows it only while a bound flag is on, or `!Name` while it is off |
| `Color` | replaces its style's color with a bound color |
| `Image` | the texture an image shows |
| `Follow` | sits on a bound screen point instead of in its parent, kept to its `Anchor` around the point; hidden, with its children, while the point is not bound |

Sizes and offsets are in units of a screen 720 tall (change it with `Height` under `[Widget]`), so a screen looks the same in any window: it is scaled to fill the picture's height.

A file that is not valid TOML, or a value of the wrong kind (a color that is not `#RRGGBBAA`, an `Image` or `Font` that is not an asset id), fails to load with the file, line or widget, and the reason: `Hud.widget:3: expected '='.` A screen being edited keeps its last good version until the file loads again.

## A style file

```toml
[[Style]]
Name = "Hud"
Font = "f421e16c-6008-42ce-b551-ce51e5bc106c"   # a .ttf asset
FontSize = 22
Color = "#E4E7ECFF"
```

A style can also set `Background` (a box's color), `Fill` (a bar's color), and `FocusColor` and `FocusBackground` for a button that has the focus. Code can read a style's color with `GetStyleColor("Color.Danger")`, so the game's colors live in the file too.

## Drawing a screen

Load the screen once, then draw it from your game's `OnDrawUI`:

```cpp
TResult<TUniquePtr<MWidgetScreen>> Loaded = MWidgetScreen::Load(Application.GetRenderAssets(), Application.GetUI(), View.HudScreen);

void MMyGame::OnDrawUI(const SUICanvas& Canvas, const TOptional<FCameraView>& View)
{
    FWidgetBindings Bindings;
    Bindings.Texts.Add("Score", FString::Format("{}", Score));
    Bindings.Numbers.Add("Oxygen", Oxygen / MaxOxygen);
    Bindings.Flags.Add("LowOxygen", Oxygen < 25.0f);
    Hud->Draw(Canvas, Bindings);
}
```

`Draw` places the widgets with `FWidgetLayout` (which also finds buttons and styles), keeps the focus and the clicked button, then draws them. A changed `.widget` or `.style` file is read again on the next `Draw`.

`FWidgetKeys::Add(Bindings, Input)` adds a `Keys.<Action>` text for every input action, so a widget can say `"{Keys.Mine} to mine"` and follow the player's bindings ([Input](Input.md#key-hints)).

## Following the world

`OnDrawUI` also gets the view the picture was seen through, in the canvas's points, perspective included. It is unset when the world has no camera. Project a world point with it, and bind where it lands, in the canvas's points; a widget with `Follow` sits there, and hides while the point is unbound:

```toml
[[Node]]
Name = "BayMarker"
Anchor = "Center"                  # centered on the point; Bottom would sit above it
Size = [14, 14]
Style = "BayMarker"
Follow = "Bay"
```

```cpp
void MMyGame::OnDrawUI(const SUICanvas& Canvas, const TOptional<FCameraView>& View)
{
    FWidgetBindings Bindings;
    if (View.IsSet())
    {
        const FCameraPoint Bay = View->Project(BayLocation, Canvas.GetSize());
        if (Bay.Depth > 0.0f)                                  // in front of the camera
        {
            Bindings.Points.Add("Bay", Bay.Screen);
        }
    }
    Hud->Draw(Canvas, Bindings);
}
```

A followed widget is not kept inside the screen's edges.

## Buttons and menus

The buttons of a screen make a menu. The mouse focuses a button by hovering it and chooses it by clicking; keys and a gamepad move the focus with `MoveFocus(-1)` or `MoveFocus(1)`, from your own menu actions.

```cpp
const FString& Clicked = Menu.GetClickedButton();          // set during the last Draw
if (Input.WasActionPressed(StartAction) || !Clicked.IsEmpty())
{
    const FString Chosen = Clicked.IsEmpty() ? Menu.GetFocusedButton() : Clicked;
    if (Chosen == "Quit") { Application.RequestExit(); }
}
```

## Drawing your own

The canvas that `OnDrawUI` gets also draws directly, for what a widget file cannot say, such as an arrow that turns toward home. It is the same `SUICanvas` the tools draw with. Positions are in points from the game picture's top-left corner, and a box is given by its two corners:

| Call | Draws or gives |
| --- | --- |
| `FillRect(Min, Max, Color)` | a filled box |
| `Line(From, To, Color, Thickness)` | a line, `Thickness` points wide (1 by default) |
| `Image(TextureId, Min, Max, Tint, Angle)` | a texture, turned by `Angle` radians about its center |
| `Text(Font, FontSize, Position, Text, Color)` | text in any font at any size; `MeasureText` gives its size |
| `GetSize()`, `GetMousePosition()`, `IsHovered()`, `WasClicked()` | the picture's size and the mouse over it |

`Screen.GetScale(Canvas.GetSize().Y)` gives the points per widget unit, so your own drawing scales with the screen. The editor's play view calls `OnDrawUI` too.

Edit `.widget` and `.style` files in a text editor; outside Shipping builds a screen reads them again when they change.

## Next

[Guide 9](../Guides/09-ReadingInput.md) reads input; its actions drive menus and fill key hints.
