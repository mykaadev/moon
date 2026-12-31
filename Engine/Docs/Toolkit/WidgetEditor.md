# Widget Editor

The Widget Editor makes what the player sees over the game: a score, a health bar, a menu, an inventory. You place the widgets on a picture of the screen, and see at once how it looks.

![The Widget Editor: the list of widgets and the preview values on the left, the screen in the middle, and the values of the chosen widget on the right](Images/Widget-Window.png)

| Part | What it is for |
| --- | --- |
| **Widgets**, on the left | Add a widget, choose one, and put one inside another |
| **Preview Values**, below | Give the picture something to show. The game does not use them |
| **Screen**, in the middle | Drag widgets to their place, and see other screen sizes |
| **Anchor** and the values, on the right | Set where the chosen widget stays, and what it shows |

Each change is saved at once. `Ctrl Z` takes it back.

## Open it

Double-click a widget file in the **Content Browser**. If you have none yet, select **New > Widget**. For the fonts and the colors, select **New > Style**.

## Make a score

1. In the **Screen** section on the right, choose your style file in **Styles**.
2. Click **Add Widget** and select **Text**.
3. Write `Score: {Score}` in **Text**.
4. Click the top right square of **Anchor**. The text now stays in that corner on every screen.
5. Drag the text in the picture to where you want it.

The part in braces is a value of your game. It now also shows in **Preview Values**, where you can type a number to see how it looks.

For a value of a component, no code is necessary: write `{Health.Current}`. For other values, [your code gives them](../Technical/GameUI.md#4-draw-it).

## Choose where it stays

The **Anchor** is the corner or the side that a widget keeps to. The distance to it stays the same on a wide and on a narrow screen. **Fill** covers all of the screen, or all of the widget around it.

![The nine squares of the anchor, and the large one for Fill](Images/Widget-Anchor.png)

Select **21:9**, **4:3** or **16:10** above the picture to see other screens, and **Phone** or **Upright** for a phone that lies or stands. Turn on **Safe Area** to see the part that every display shows.

## Show a list

A **List** shows the widgets inside it once for each item, such as the things in a bag or the answers in a talk.

1. Click **Add Widget** and select **List**.
2. Write the name of your list in **Items**, such as `Inventory.Items`.
3. Keep the list selected, and add a **Text** or a **Button**. It goes inside the list, and is the look of one item.
4. In its **Text**, write the name of a value of the item, such as `{Name}`.
5. In **Preview Values**, move the slider of the list to see it with more or fewer items.

![A list with three buttons beside each other, made from the one button inside it](Images/Widget-List.png)

**Columns** sets how many items are beside each other, **Item Size** how large they are, and **Gap** the room between them. When there are more items than room, the player scrolls.

To give the items from a component or from code, see [Show an inventory](../Technical/GameUI.md#show-an-inventory).

## Add your own type of widget

<img src="Images/Widget-Add.png" width="330" alt="The Add Widget menu, with the types of the engine, and a dial that the Sandbox project adds">

A small C++ struct adds a type to the **Add Widget** menu, such as a dial or a map. Its properties then show on the right as those of any other widget. See [Make a widget of your own](../Technical/GameUI.md#make-a-widget-of-your-own).

## When something is wrong

| You see | Do this |
| --- | --- |
| A warning sign beside a name in **Preview Values** | The component has no such property. Point at it to see why |
| A text without a font or a color | Choose a **Style**. When the list is empty, choose the **Styles** file of the screen first |
| A widget named *Unknown* | The module with its type is not part of this project. The file keeps it as it is |
| A widget that you cannot see | Another one may cover it. Right-click it in the list and select **Bring Forward** |

## Shortcuts

| Keys | Action |
| --- | --- |
| Arrows | Move the widget by one unit |
| `Shift` and an arrow | Move it by ten |
| `Ctrl D` | Copy it |
| `Del` | Delete it |

## More

[Game UI](../Technical/GameUI.md) shows how your game loads and draws a screen, and has all values of the files.
