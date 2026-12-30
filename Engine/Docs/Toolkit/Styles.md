# Styles

A **style** says how a text, a button or a bar of your game looks: its font, its size and its colors. Many screens can use the same styles, so one change here changes all of them.

![A style file with four styles: Title, Small, Box and Bar](Images/Styles-Table.png)

The picture shows `UI/StatusStyle` of the project Sandbox.

## Make your styles

1. Drag a font, such as a `.ttf` file, into the **Content Browser**.
2. Right-click the empty ground, select **New > Style**, and give it a name.
3. Double-click it. The table has one style.
4. Change its **Name** and the other values. Its row changes at once.
5. Click **New Style** for the next one. It starts as a copy of the style that you chose.

A small game needs only a few: a large text, a small text, a button and a box.

| Column | What it does |
| --- | --- |
| **Font**, **Font Size** | The letters, and how high they are. A style for texts needs a font |
| **Color** | The color of the text |
| **Background** | The color behind it. `#00000000` shows nothing |
| **Fill** | The full part of a bar |
| **Focus Background**, **Focus Color** | The same for the button that is selected |

The last two digits of a color say how much it covers: `FF` covers all, `80` about half.

## Use them in a screen

1. Open your widget, as in [Widget Editor](WidgetEditor.md).
2. Select your file in **Styles**, below **Screen**.
3. Click a text or a button, and choose its **Style**.

## Tidy up

Right-click a style to copy or delete it, or press `Ctrl D` and `Delete`. `Ctrl Z` takes back each change.

## When something is wrong

| You see | Do this |
| --- | --- |
| A text looks plain after you renamed a style | The widgets keep the old name. Choose the style again in each of them |
| A text does not show at all | Its style has no **Font** |
| Letters show as boxes | The font does not have them. Take another font |
| The button that is selected looks like the others | Give **Focus Background** a color that covers more |

## More

[Game UI](../Technical/GameUI.md) explains how to change styles in code, and what is in the file.
