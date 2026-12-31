# Touch Controls

A player with a touch screen has no keys. You put a stick and buttons on the screen, and each of them starts an [input action](Input.md), as a key does. The rest of your game stays as it is.

![A game with a stick for each thumb: the left one walks, the right one looks around](Images/Touch-Controls.png)

## Put a stick on the screen

1. In the **Content Browser**, open your widget asset. To make one, see the [Widget Editor](WidgetEditor.md).
2. Click **Add Widget**, and select **Stick**.
3. In **Action**, write the name of the action that walks, such as `Move`.
4. Set **Anchor** to **Bottom Left**, where the left thumb is.
5. In **Visible When**, write `Input.Touch`. The stick then shows only to a player who touches the screen.

![The widget editor with a stick, and its fields on the right](Images/Touch-Editor.png)

| Value | What it does |
| --- | --- |
| **Reach** | How far the knob goes from the middle |
| **Knob** | How large the knob is |
| **Comes to Finger** | The stick appears where the finger goes down. Make its box as large as half of the screen |

## Add a button

1. Click **Add Widget**, and select **Button**.
2. In **Action**, write the name of the action, such as `Jump`.
3. Give it the same **Visible When**.

The action is on for as long as the finger stays. For a round button, set **Rounding** in its [style](Styles.md) to half of its height.

## Tap and swipe

Some games need no buttons. A finger can tap the game itself, swipe over it or drag:

1. Open your input asset, and click an action.
2. Click **+** over the keys, then click the arrow beside the new key.
3. Under **Touch**, choose **Tap**, **Swipe Left** or another one.

A finger on a stick or a button does not count as a tap or a swipe.

## Try it with the mouse

1. Click the arrow beside **Play**, and turn on **Touch with the Mouse**.
2. Press **Play**. The left mouse button is now a finger.

![The menu beside Play with Touch with the Mouse](Images/Touch-Play.png)

It is off again when you open the editor the next time.

## Fit an upright phone

1. In the widget editor, select **Upright** over the picture.
2. If the widgets lie over each other, set **Width** in the **Screen** section to the room that they need, such as `640`.

![The same controls on an upright phone](Images/Touch-Upright.png)

The widgets keep away from a notch by themselves.

## When something is wrong

| You see | Do this |
| --- | --- |
| The controls do not show | Touch the screen once. They hide again when the player uses a key or a gamepad |
| The stick moves, and the player does not | Check the name in **Action**, and that the context of that action is on |
| A swipe is a drag | The finger was too slow. Raise **Swipe Seconds** in **Edit > Settings**, under **Touch** |
| The game reacts to a press on a button | It reads the mouse directly. Let it read an action |

## More

[Game UI](../Technical/GameUI.md#play-with-fingers) and [Input](../Technical/Input.md#use-a-touch-screen) show the files and the code.
