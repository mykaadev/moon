# Game UI

The game UI is what the player sees on top of the game: the score, the health bar, the main menu. You place the widgets of each screen in the editor, and components and code give them the values to show. For panels that only developers see, refer to [Tool Panels](ToolUI.md).

![The game UI of Playground: the coins and the time at the top, and a hint at the bottom](Images/Reference-GameUI.png)

## Concepts

| Term | Meaning |
| --- | --- |
| Screen | One widget asset, such as a HUD or a menu |
| Widget | One item on a screen: a text, a bar, an image, a button or a panel |
| Style | A font, a size and colors with a name. A style asset holds the styles |
| Binding | A value that the screen shows by name, such as `Score` or `Health.Current` |

## Make a HUD

### 1. Place the widgets

1. In the **Content Browser**, select **New**, then **Style**. Double-click it, and set the font, the size and the colors of each style.
2. Select **New**, then **Widget**. Double-click it.
3. In the **Screen** section, select your style file in **Styles**.
4. Click **Add Widget**, and select **Text** or **Bar**. Drag the widget on the picture. The handle changes its size.
5. Select its **Anchor**: the corner or the side that it stays at on every screen.

![The widget editor: the list of widgets, the screen, and the fields of the chosen one](Images/Editor-WidgetEditor.png)

Each change is saved. Undo takes it back. **Preview Values** gives the picture something to show, and is not part of the game.

| To do this | Do this |
| --- | --- |
| Put a widget in a panel | Drag its row onto the row of the panel |
| Move it by one unit, or ten | Press an arrow key, or Shift and an arrow key |
| Copy or delete it | Press Ctrl D or Delete |
| Bring it to the front | Right-click it, and select **Bring Forward** |
| See another screen size | Select **21:9**, **4:3** or **16:10** |

### 2. Show a value

Write the name of a component and one of its properties. No code is necessary:

| Widget | Field | Example |
| --- | --- | --- |
| Text | **Text** | `Health: {Health.Current}` |
| Bar | **Fill** | `Health.Current / Health.Max` |
| Any | **Visible When** | `Health.IsHurt` |

The first entity with the component gives the value. For other values, use a name such as `Score` and give it in code, as in step 4.

Languages can translate the words of texts and buttons, and of properties that you mark. Refer to [Localization](Localization.md).

### 3. Load the screen

Add a property to a component or to the settings of your game, and select the file in the editor:

```cpp
#include "GameUI/Types/FGameUIAssetTypes.h"

MPROPERTY(EditAnywhere, AssetType(FGameUIAssetTypes::Widget))
FAssetId HudScreen;
```

Load the screen when the game starts, and keep it in a `TUniquePtr<MWidgetScreen>` member:

```cpp
#include "GameUI/Objects/MWidgetScreen.h"

TResult<TUniquePtr<MWidgetScreen>> Loaded = MWidgetScreen::Load(Application, HudScreen);
if (Loaded.IsError())
{
    LLogLibrary::Error(LogGame, "{}", Loaded.GetError().Message);
    return;
}
Hud = Loaded.StealValue();
```

### 4. Draw it

Override `OnDrawUI` in your game class. The engine calls it in each frame.

```cpp
#include "Rendering/Types/FCameraView.h"
#include "UI/Widgets/WUICanvasWidget.h"

void MMyGame::OnDrawUI(const WUICanvasWidget& Canvas, const TOptional<FCameraView>& View)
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

## The files

You can also write both as text. A `.style` or `.widget` file that you put in `Content` becomes a `.asset` file, and its text goes below the `#~ data` line. The editor keeps the comment at the top.

Put a font in your project, such as `Content/Fonts/Main.ttf`, which becomes `Main.asset`. Then make the file `Content/UI/Game.style`, which becomes `Game.asset`. Replace the id with the id of your font: select the font in the Content Browser, then search **Copy Asset Id** in the top bar and press `Enter`.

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

Make the file `Content/UI/Hud.widget`, which becomes `Hud.asset`. Replace the id with the id of your style.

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

The mouse works without code. For keys and gamepads, make [input actions](Input.md) that move the focus. The focus is the button that is selected. When that button hides, the focus goes to the first button that shows.

```cpp
#include "Input/Subsystems/SInputSubsystem.h"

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
    Application.QuitGame();
}
```

Put this in `OnUpdate`, and call `Menu->Draw` in `OnDrawUI` while the menu is open. `GetClickedButton` gives a click only in the update after the drawing, so a click that closes the menu counts once.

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
#include "GameUI/Libraries/LWidgetKeysLibrary.h"

LWidgetKeysLibrary::AddKeyBindings(Bindings, Input);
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

### Make a widget of your own

For a shape that the widgets cannot make, such as a speed dial, write a class in a header:

```cpp
#include "GameUI/Widgets/WWidget.h"

// A round dial for the speed
class WSpeedDialWidget final : public WWidget
{
public: // Functions
    void OnDraw(const WUICanvasWidget& Canvas, const FWidgetRect& Rect, const FWidgetBindings& Bindings, const SLocalizationSubsystem& Localization, float Scale) override;

    void AddNames(TArray<FWidgetBindingName>& Names) const override { Names.Emplace(Value, EWidgetBinding::Number); }

private: // Variables
    /** The number from 0 to 1 that the needle shows */
    MPROPERTY(EditAnywhere)
    FString Value;
};
```

Register it in your module:

```cpp
#include "GameUI/Registries/MWidgetTypeRegistry.h"

Registries.GetRegistry<MWidgetTypeRegistry>().Register<WSpeedDialWidget>();
```

It is now in the **Add Widget** menu, and its properties are fields in the editor. `AddNames` tells which names it reads, so `Vehicle.Speed` works in it too. In the file it is `Type = "Custom"`, with `Class = "SpeedDial"` and `Values = { Value = "Speed" }`.

To draw words in the language of the player, ask `Localization` for them. Include `Localization/Subsystems/SLocalizationSubsystem.h`, and add `"Localization"` to the `Dependencies` of your module:

```cpp
const FString Title = Localization.GetText(MTEXT("Hud.Speed", "Speed"));
```

### Draw without a widget

To draw something once, such as a compass, draw on `Canvas`:

```cpp
Canvas.FillRect(FVector2(20.0f, 20.0f), FVector2(120.0f, 40.0f), FColor::White());
```

The two points are corners, measured from the top left of the picture. `WUICanvasWidget` can also draw lines, circles, images and text.

## Reference

### Widget keys

| Key | Default | Meaning |
| --- | --- | --- |
| `Name` | necessary | The name of the widget |
| `Type` | `"Panel"` | `Panel`, `Text`, `Bar`, `Image`, `Button` or `Custom` |
| `Class` | empty | The class that draws a `Custom` widget |
| `Values` | empty | The properties of that class |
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

In the `[Widget]` section, `Styles` is the id of the style file. `Category` is the category of the words for translators, such as `Menu.Pause`. Empty is the name of the file. `Height` is the height of the screen in units, and its default is 720. All sizes are in these units, so a screen looks the same at each resolution.

### Style keys

| Key | Default | Meaning |
| --- | --- | --- |
| `Name` | necessary | The name of the style |
| `Font` | empty | The id of a font. Empty is the font of the tools |
| `FontSize` | `24` | The height of the text, in units |
| `Color` | white | The color of the text, and the tint of an image |
| `Background` | transparent | The color behind the widget |
| `Fill` | white | The color of the full part of a bar |
| `FocusBackground` | `"#FFFFFF28"` | The color behind the focused button |
| `FocusColor` | white | The text color of the focused button |

## Debug

- If a text shows `{Score}`, your code did not add that binding.
- If a name in **Preview Values** has a warning, the component has no such property, or one of the wrong type. Point at it to see why.
- If a widget does not find its style after you rename the style, select the style again.
- If a file has an error, the screen keeps its last correct version. The log tells you what is wrong.
- To find a widget on the screen, open the UI inspector (`ui.inspect`) and pick it. It shows the widget's anchor, text, style and flags, and **Open Code** opens its line in the widget's `.asset` file. See [Tool UI](ToolUI.md).

## Source

| Type | Responsibility |
| --- | --- |
| `MWidgetScreen` | Loads and draws one screen and holds its focus |
| `FWidgetBindings` | The values that your code gives to a screen |
| `LWidgetPathsLibrary` | Finds the values that components give by name |
| `WWidget`, `MWidgetTypeRegistry` | A widget that your class draws, and the list of those classes |
| `MWidgetAssetEditor`, `MStyleAssetEditor` | The tabs of both files in the editor |
| `FWidgetTree`, `FWidgetStyleSet` | The contents of a widget and a style asset |
| `WUICanvasWidget` | Draws shapes and text |

The module is in `Engine/Source/Features/GameUI`.
