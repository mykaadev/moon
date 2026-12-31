# Game UI

The game UI is what the player sees on top of the game: the score, the health bar, the main menu. You place the widgets of each screen in the editor, and components and code give them the values to show. For panels that only developers see, refer to [Tool Panels](ToolUI.md).

![The game UI of Playground: the coins and the time at the top, and a hint at the bottom](Images/Reference-GameUI.png)

## Concepts

| Term | Meaning |
| --- | --- |
| Screen | One widget asset, such as a HUD or a menu |
| Widget | One item on a screen: a text, a bar, an image, a button, a panel, a list, or one of your own |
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

Each change is saved. Undo takes it back. **Preview Values** gives the picture something to show, and is not part of the game. The [guide of the Widget Editor](../Toolkit/WidgetEditor.md) shows every part of it.

| To do this | Do this |
| --- | --- |
| Put a widget in a panel or a list | Drag its row onto the row of the panel or the list |
| Move it by one unit, or ten | Press an arrow key, or Shift and an arrow key |
| Copy or delete it | Press Ctrl D or Delete |
| Bring it to the front | Right-click it, and select **Bring Forward** |
| See another screen size | Select **21:9**, **4:3**, **16:10**, or **Phone** and **Upright** for a phone |

### 2. Show a value

Write the name of a component and one of its properties. No code is necessary:

| Widget | Field | Example |
| --- | --- | --- |
| Text | **Text** | `Health: {Health.Current}` |
| Bar | **Fill** | `Health.Current / Health.Max` |
| Image | **Image From** | `Player.Portrait` |
| List | **Items** | `Inventory.Items` |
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
Style = "Hud"
What = { Type = "TextContent", Text = "SCORE {Score}" }
Anchor = "TopRight"
Offset = [20, 20]

[[Node]]
Name = "HealthBar"
Style = "Bar"
What = { Type = "BarContent", Value = "Health" }
Anchor = "TopLeft"
Offset = [20, 20]
Size = [260, 14]
```

Each `[[Node]]` is one widget. `What` is its type and the fields of that type; without it, the widget is a panel. `Anchor` is the corner that it stays in, and `Offset` is the distance from that corner. `{Score}` and `Health` are bindings.

## Common tasks

### Make a menu

Add buttons to a screen:

```toml
[[Node]]
Name = "Play"
Style = "Button"
What = { Type = "ButtonContent", Text = "PLAY" }
Anchor = "Center"
Size = [240, 34]

[[Node]]
Name = "Quit"
Style = "Button"
What = { Type = "ButtonContent", Text = "QUIT" }
Anchor = "Center"
Offset = [0, 40]
Size = [240, 34]
```

The mouse and fingers work without code. A click counts when the button goes up on the widget where it went down. For keys and gamepads, make [input actions](Input.md) that move the focus. The focus is the button that is selected. When that button hides, the focus goes to the first button that shows.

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

Put this in `OnUpdate`, and call `Menu->Draw` in `OnDrawUI` while the menu is open. `GetClickedButton` gives a click for one frame. The game does not get a press on a button, so a click on **Pause** does not also fire a weapon.

### Show an inventory

A **List** widget shows the widgets inside it once for each item. Add a **List**, then add a **Text** and an **Image** while the list is selected. They are the look of one item.

![A list in the widget editor, with three items in the picture](Images/Editor-WidgetList.png)

When a component has the items, no code is necessary. Write the name of its list in **Items**:

```cpp
// One thing that the player carries
struct FCarriedItem final
{
    MPROPERTY(EditAnywhere)
    FString Name;

    MPROPERTY(EditAnywhere)
    int32 Count = 1;

    MPROPERTY(EditAnywhere, AssetType(FAssetsAssetTypes::Texture))
    FAssetId Icon;
};

// What the player carries
struct CInventoryComponent final
{
    MPROPERTY(EditAnywhere)
    TArray<FCarriedItem> Items;
};
```

Here **Items** is `Inventory.Items`. The text of an item is `{Name} x{Count}`, and its image takes its picture from `Icon`. In a list of numbers or words, each item has the name `Value`.

Code can give the items too. Each item has its own bindings:

```cpp
TArray<FWidgetBindings>& Answers = Bindings.Lists.FindOrAdd("Answers");
for (const FString& Words : Choices)
{
    Answers.Emplace().Texts.Add("Text", Words);
}
```

A name that the item does not have is read from the bindings around the list.

| Field | Meaning |
| --- | --- |
| **Columns** | The number of items beside each other |
| **Item Size** | The size of one item. A width of 0 shares the width of the list |
| **Gap** | The room between two items |
| **Scroll** | Cuts the items at the edges of the list, and scrolls |

A list with a height of 0 is as high as its items. A list with less room scrolls with the mouse wheel, with a finger, and to the button that has the focus.

To know which item the player chose, put a button in the list:

```cpp
if (Bag->GetClickedButton() == "Take")
{
    Take(Bag->GetClickedItem());
}
```

`GetFocusedItem` gives the item of the button that has the focus. To move the focus in a grid, use `MoveFocusTowards` with a direction, such as `FVector2(0.0f, 1.0f)` for down.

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

Make a **Panel** widget, then set `Parent` to its name in the other widgets. Their anchors are then the corners of the panel. A parent must come before its children in the file.

To cover the whole screen, such as to make the game darker behind a menu, use `Anchor = "Fill"`.

### Show the key for an action

Write `{Keys.Jump}` in a text. Then add the keys of all actions to the bindings:

```cpp
#include "GameUI/Libraries/LWidgetKeysLibrary.h"

LWidgetKeysLibrary::AddKeyBindings(Bindings, Input);
```

### Play with fingers

A **Stick** and a **Button** drive an input action while a finger or the mouse holds them. Your code reads the action as always, so it does not know that there is a touch screen:

```toml
[[Node]]
Name = "Walk"
Style = "Stick"
What = { Type = "StickContent", Action = "Move" }
Anchor = "BottomLeft"
Offset = [48, 48]
Size = [180, 180]
Visible = "Input.Touch"

[[Node]]
Name = "Jump"
Style = "Button"
What = { Type = "ButtonContent", Text = "Jump", Action = "Jump" }
Anchor = "BottomRight"
Offset = [72, 72]
Size = [120, 120]
Visible = "Input.Touch"
```

Three flags are always there: `Input.Touch`, `Input.Gamepad` and `Input.Keys`. One of them is on: the device that the player used last. The [guide of touch controls](../Toolkit/TouchControls.md) shows it in the editor. For taps and swipes on the game itself, refer to [Input](Input.md#use-a-touch-screen).

### Fit an upright phone

A screen is scaled to the height of the picture. On an upright phone there is not much width, so the widgets can lie over each other. Set `Width` in the `[Widget]` section to the width that your widgets need, such as 640. A narrow picture then makes the screen smaller.

The widgets keep away from a notch and from round corners. Only a widget with `Anchor = "Fill"` that lies directly on the screen goes on behind them, so a background has no border.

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

For a shape that the widgets cannot make, such as a speed dial, derive a struct from `FWidgetContent` in a header. The build finds it, so you do not register it:

```cpp
#include "GameUI/Types/FWidgetContent.h"

// A round dial for the speed
struct MSTRUCT(DisplayName("Speed Dial"), Category("My Game")) FSpeedDialContent final : public FWidgetContent
{
    void Draw(const FWidgetDrawing& Drawing) const override;

    void AddNames(TArray<FWidgetBindingName>& Names) const override { Names.Emplace(Value, EWidgetBinding::Number); }

    /** The number from 0 to 1 that the needle shows */
    MPROPERTY(EditAnywhere)
    FString Value;
};
```

```cpp
#include "GameUI/Types/FWidgetDrawing.h"
#include "GameUI/Types/FWidgetValues.h"
#include "UI/Widgets/WUICanvasWidget.h"

void FSpeedDialContent::Draw(const FWidgetDrawing& Drawing) const
{
    const float* const Speed = Drawing.Values.FindNumber(Value);
    const float Radius = Drawing.Rect.Size.Y * 0.5f * (Speed != nullptr ? *Speed : 0.0f);
    Drawing.Canvas.FillCircle(Drawing.Rect.Position + Drawing.Rect.Size * 0.5f, Radius, Drawing.Style.Color);
}
```

It is now in the **Add Widget** menu, and its properties are fields in the editor. `AddNames` tells which names it reads, so `Vehicle.Speed` works in it too. In the file it is `What = { Type = "SpeedDialContent", Value = "Speed" }`.

`Drawing` also has `DrawText` and `DrawImage`, which use the style of the widget, and the scale: multiply sizes in units of the screen by `Drawing.Scale`.

Override more functions for more control:

| Function | Use it to |
| --- | --- |
| `FindText` | Give words that are translated and filled with values. They come in `Drawing.Words` |
| `IsButton` | Let the mouse, fingers and the keys choose the widget |
| `TakesPresses`, `OnHeld` | Let a finger or the mouse hold it, and drive input actions, as a stick does. `Drawing.Hold` tells where it is held |
| `Measure` | Give the size of the widget where its size is 0 |
| `PlaceInside` | Choose where the widgets inside it go, such as in a circle around it, and how many times they show |

To draw other words in the language of the player, ask `Drawing.Localization` for them. Include `Localization/Subsystems/SLocalizationSubsystem.h`, and add `"Localization"` to the `Dependencies` of your module:

```cpp
const FString Title = Drawing.Localization.GetText(MTEXT("Hud.Speed", "Speed"));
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
| `What` | a panel | What the widget shows: a table with its `Type` and the keys of that type |
| `Parent` | empty | The widget that contains this one. Empty is the whole screen |
| `Anchor` | `"TopLeft"` | `TopLeft`, `Top`, `TopRight`, `Left`, `Center`, `Right`, `BottomLeft`, `Bottom`, `BottomRight` or `Fill` |
| `Offset` | `[0, 0]` | The distance from the anchor, toward the center |
| `Size` | `[0, 0]` | Width and height. A size of 0 fits the words, or the items of a list |
| `Style` | empty | The name of a style |
| `Visible` | empty | The flag that shows the widget |
| `Color` | empty | The color that replaces the color of the style |
| `Follow` | empty | The point that the widget stays on |

### Types of widgets

| `Type` | Keys |
| --- | --- |
| `PanelContent` | None. It only holds other widgets |
| `TextContent` | `Text`: the words, with bindings in braces. `Align`: `Left`, `Center` or `Right` |
| `ButtonContent` | The same as a text. `Align` is `Center`. `Action`: the input action that it fires while it is held |
| `StickContent` | `Action`: the input action that it drives. `Reach` and `Knob`: how far the knob goes, and how large it is. `DeadZone`: the part of the way that does nothing. `bComesToFinger`: it appears where the finger goes down |
| `BarContent` | `Value`: the number that fills it, from 0 to 1 |
| `ImageContent` | `Image`: the id of a texture. `Source`: the name of a picture that a component or code gives in place of it |
| `ListContent` | `Items`: the name of the list. `Columns`, `ItemSize`, `Gap` and `bScroll` |

A widget of your own has the name of its struct without the `F`.

### Keys of the screen

In the `[Widget]` section, `Styles` is the id of the style file. `Category` is the category of the words for translators, such as `Menu.Pause`. Empty is the name of the file. `Height` is the height of the screen in units, and its default is 720. All sizes are in these units, so a screen looks the same at each resolution. `Width` is the width that the widgets need, and its default is 0: any width is good.

### Style keys

| Key | Default | Meaning |
| --- | --- | --- |
| `Name` | necessary | The name of the style |
| `Font` | empty | The id of a font. Empty is the font of the tools |
| `FontSize` | `24` | The height of the text, in units |
| `Color` | white | The color of the text, and the tint of an image |
| `Background` | transparent | The color behind the widget |
| `Rounding` | `0` | How round the corners of the background are, in units. Half of the height makes a circle of a square |
| `Fill` | white | The color of the full part of a bar, and of the plate of a stick |
| `FocusBackground` | `"#FFFFFF28"` | The color behind a button that has the focus or is held down |
| `FocusColor` | white | The text color of a button that has the focus or is held down |

## Debug

- If a text shows `{Score}`, your code did not add that binding.
- If a name in **Preview Values** has a warning, the component has no such property, or one of the wrong type. Point at it to see why.
- If a widget does not find its style after you rename the style, select the style again.
- If a widget shows nothing and the log says that its type is not known, the module with that type is not part of your game. The file keeps the widget as it is.
- If a file has an error, the screen keeps its last correct version. The log tells you what is wrong.
- To find a widget on the screen, open the UI inspector (`ui.inspect`) and pick it. It shows the widget's anchor, text, style and flags, and **Open Code** opens its line in the widget's `.asset` file. See [Tool UI](ToolUI.md).

## Source

| Type | Responsibility |
| --- | --- |
| `MWidgetScreen` | Loads and draws one screen and holds its focus |
| `FWidgetBindings` | The values that your code gives to a screen |
| `LWidgetPathsLibrary` | Finds the values that components give by name |
| `FWidgetContent` | What a widget shows. Each type derives from it, also those of your game |
| `FWidgetValues` | The values that a widget reads by name |
| `MWidgetLayout` | Where each widget is, with the focus and the scrolling |
| `MWidgetAssetEditor`, `MStyleAssetEditor` | The tabs of both files in the editor |
| `FWidgetTree`, `FWidgetStyleSet` | The contents of a widget and a style asset |
| `WUICanvasWidget` | Draws shapes and text |

The module is in `Engine/Source/Features/GameUI`.
