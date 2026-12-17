# Game UI

The game UI is what the player sees on top of the game: the score, the health bar, the main menu. You describe each screen in a text file, and your code gives it the values to show. For panels that only developers see, refer to [Tool Panels](ToolUI.md).

![The game UI of Playground: the coins and the time at the top, and a hint at the bottom](Images/Reference-GameUI.png)

## Concepts

| Term | Meaning |
| --- | --- |
| Screen | One `.widget` file, such as a HUD or a menu |
| Widget | One item on a screen: a text, a bar, an image, a button or a panel |
| Style | A font, a size and colors with a name. A `.style` file holds the styles |
| Binding | A value that your code gives to the screen by name, such as `Score` |

## Make a HUD

### 1. Write the styles

Put a font in your project, such as `Content/Fonts/Main.ttf`. Then make the file `Content/UI/Game.style`. Replace the id with the id of your font, which is in the file `Main.ttf.meta`.

```toml
[[Style]]
Name = "Hud"
Font = "f421e16c-6008-42ce-b551-ce51e5bc106c"
FontSize = 22
Color = "#E4E7ECFF"

[[Style]]
Name = "Bar"
Background = "#1C1F26FF"
Fill = "#4FC3F7FF"
```

Colors are red, green, blue and alpha.

### 2. Write the screen

Make the file `Content/UI/Hud.widget`. Replace the id with the id of your style file.

```toml
[Widget]
Styles = "25fe8963-0c6d-4379-9439-cd1d1de73cfb"

[[Node]]
Name = "Score"
Type = "Text"
Anchor = "TopRight"
Offset = [20, 20]
Style = "Hud"
Text = "SCORE {Score}"

[[Node]]
Name = "HealthBar"
Type = "Bar"
Anchor = "TopLeft"
Offset = [20, 20]
Size = [260, 14]
Style = "Bar"
Value = "Health"
```

Each `[[Node]]` is one widget. `Anchor` is the corner that it stays in, and `Offset` is the distance from that corner. `{Score}` and `Health` are bindings.

### 3. Load the screen

Add a property to a component or to the settings of your game, and select the file in the editor:

```cpp
MPROPERTY(EditAnywhere, AssetType(FGameUIAssetTypes::Widget))
FAssetId HudScreen;
```

Load the screen when the game starts, and keep it in a `TUniquePtr<MWidgetScreen>` member:

```cpp
#include "GameUI/MWidgetScreen.h"

TResult<TUniquePtr<MWidgetScreen>> Loaded =
    MWidgetScreen::Load(Application.GetSubsystem<MRenderAssets>(), Application.GetUI(), HudScreen);
if (Loaded.IsError())
{
    FLog::Error(LogGame, "{}", Loaded.GetError().Message);
    return;
}
Hud = Loaded.StealValue();
```

### 4. Draw it

Override `OnDrawUI` in your game class. The engine calls it in each frame.

```cpp
void MMyGame::OnDrawUI(const SUICanvas& Canvas, const TOptional<FCameraView>& View)
{
    FWidgetBindings Bindings;
    Bindings.Texts.Add("Score", FString::Format("{}", Score));
    Bindings.Numbers.Add("Health", Health / MaxHealth);
    if (Hud.IsValid())
    {
        Hud->Draw(Canvas, Bindings);
    }
}
```

You can edit both files while the game runs. The screen changes when you save.

## Common tasks

### Make a menu

Add buttons to a screen:

```toml
[[Node]]
Name = "Play"
Type = "Button"
Anchor = "Center"
Size = [240, 34]
Align = "Center"
Style = "Button"
Text = "PLAY"

[[Node]]
Name = "Quit"
Type = "Button"
Anchor = "Center"
Offset = [0, 40]
Size = [240, 34]
Align = "Center"
Style = "Button"
Text = "QUIT"
```

The mouse works without code. For keys and gamepads, make [input actions](Input.md) that move the focus. The focus is the button that is selected.

```cpp
if (Input.WasActionPressed(MenuUpAction))
{
    Menu->MoveFocus(-1);
}
if (Input.WasActionPressed(MenuDownAction))
{
    Menu->MoveFocus(1);
}

FString Chosen = Menu->GetClickedButton();
if (Input.WasActionPressed(MenuSelectAction))
{
    Chosen = Menu->GetFocusedButton();
}
if (Chosen == "Play")
{
    StartGame();
}
else if (Chosen == "Quit")
{
    Application.RequestExit();
}
```

Put this in `OnUpdate`, and call `Menu->Draw` in `OnDrawUI` while the menu is open.

### Show or hide a widget

Give the widget the name of a flag: `Visible = "LowHealth"`. Then set the flag in code:

```cpp
Bindings.Flags.Add("LowHealth", Health < 25.0f);
```

To hide the widget while the flag is true, write `"!LowHealth"`. When a widget is hidden, its children are hidden too.

### Change a color from code

Write `Color = "ScoreColor"` in the widget, and add the color to the bindings. To keep all colors in the style file, read the color from a style:

```cpp
Bindings.Colors.Add("ScoreColor", Hud->GetStyleColor("Good"));
```

### Put widgets in a box

Make a `Panel` widget, then set `Parent` to its name in the other widgets. Their anchors are then the corners of the panel. A parent must come before its children in the file.

To cover the whole screen, such as to make the game darker behind a menu, use `Anchor = "Fill"`.

### Show the key for an action

Write `{Keys.Jump}` in a text. Then add the keys of all actions to the bindings:

```cpp
#include "GameUI/Library/FWidgetKeys.h"

FWidgetKeys::Add(Bindings, Input);
```

### Put a marker on an object

Write `Follow = "Target"` in a widget. Then give the place of the object on the screen:

```cpp
if (View.IsSet())
{
    const FCameraPoint Point = View->Project(TargetLocation, Canvas.GetSize());
    if (Point.Depth > 0.0f)
    {
        Bindings.Points.Add("Target", Point.Screen);
    }
}
```

`Depth` is negative for an object behind the camera. Without a point, the widget is hidden.

### Draw something special

For a shape that widgets cannot make, such as a compass, draw on `Canvas`:

```cpp
#include "UI/Widgets/SUICanvas.h"

Canvas.FillRect(FVector2(20.0f, 20.0f), FVector2(120.0f, 40.0f), FColor::White());
```

The two points are corners, measured from the top left of the picture. `SUICanvas` can also draw lines, circles, images and text.

## Reference

### Widget keys

| Key | Default | Meaning |
| --- | --- | --- |
| `Name` | necessary | The name of the widget |
| `Type` | `"Panel"` | `Panel`, `Text`, `Bar`, `Image` or `Button` |
| `Parent` | empty | The widget that contains this one. Empty is the whole screen |
| `Anchor` | `"TopLeft"` | `TopLeft`, `Top`, `TopRight`, `Left`, `Center`, `Right`, `BottomLeft`, `Bottom`, `BottomRight` or `Fill` |
| `Offset` | `[0, 0]` | The distance from the anchor, toward the center |
| `Size` | `[0, 0]` | Width and height. A text or a button without a size fits its words |
| `Style` | empty | The name of a style |
| `Text` | empty | The words, with bindings in braces |
| `Align` | `"Left"` | `Left`, `Center` or `Right` |
| `Value` | empty | The number that fills a bar, from 0 to 1 |
| `Image` | empty | The id of a texture |
| `Visible` | empty | The flag that shows the widget |
| `Color` | empty | The color that replaces the color of the style |
| `Follow` | empty | The point that the widget stays on |

In the `[Widget]` section, `Styles` is the id of the style file. `Height` is the height of the screen in units, and its default is 720. All sizes are in these units, so a screen looks the same at each resolution.

### Style keys

| Key | Default | Meaning |
| --- | --- | --- |
| `Name` | necessary | The name of the style |
| `Font` | empty | The id of a font |
| `FontSize` | `24` | The height of the text, in units |
| `Color` | white | The color of the text |
| `Background` | transparent | The color behind the widget |
| `Fill` | white | The color of the full part of a bar |
| `FocusBackground` | `"#FFFFFF28"` | The color behind the focused button |
| `FocusColor` | white | The text color of the focused button |

## Debug

- If a text does not appear, make sure that its style has a font.
- If a text shows `{Score}`, your code did not add that binding.
- If a file has an error, the screen keeps its last correct version. The log tells you what is wrong.
- To find a widget on the screen, open the UI inspector (`ui.inspect`) and pick it. It shows the widget's anchor, text, style and flags, and **Open Code** opens its line in the `.widget` file. See [Tool UI](ToolUI.md).

## Source

| Type | Responsibility |
| --- | --- |
| `MWidgetScreen` | Loads and draws one screen and holds its focus |
| `FWidgetBindings` | The values that your code gives to a screen |
| `FWidgetTree`, `FWidgetStyleSet` | The contents of a `.widget` and a `.style` file |
| `SUICanvas` | Draws shapes and text |

The module is in `Engine/Source/Engine/GameUI`.
