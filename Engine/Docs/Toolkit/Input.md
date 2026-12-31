# Input

Your game does not ask for the space bar. It asks for `Jump`, and in the tab of an input asset you decide which keys, buttons and sticks that is.

![An input asset in its tab: contexts on the left, their actions in the middle, and the keys of the chosen action beside them](Images/Input-Editor.png)

You read it from the left to the right:

| Column | What it holds |
| --- | --- |
| **Contexts** | Groups of actions that are on at the same time, such as playing or a menu |
| **Actions** | What a player can do in that group |
| **Keys** | What starts the chosen action |

## Add an action

1. In the **Content Browser**, open the `Input` folder and double-click your input asset. A new project has `Play`.
2. Click a context.
3. Click **+** over the actions, type a name, such as `OpenDoor`, and press `Enter`.
4. Press the key for it.

There is nothing to save. `Ctrl Z` takes back each step.

## Give it more keys

Players with a gamepad want the same action.

1. Click **+** over the keys.
2. Press a key, or a button of the gamepad. For a mouse button, click **Press a key…** itself with that button.

![The action OpenDoor with two keys, P and the right mouse button](Images/Input-Keys.png)

| To | Do this |
| --- | --- |
| Use another key instead | Click the key, then press the new one |
| Choose from a list, such as the motion of the mouse | Click the arrow beside the key |
| Take a key away | Click its row, and press `Del` |
| Give an action another name | Click it, and press `F2` |

The dot beside an action turns green while its key is down. So you can try it without starting the game.

## Walk and look around

Some actions are more than on or off. Set the **Type** of the action:

| Type | Use it for |
| --- | --- |
| **Bool** | On or off: jump, open a door |
| **Axis 1D** | One number: gas and brake |
| **Axis 2D** | A direction: walk |
| **Delta 1D**, **Delta 2D** | How far to move in this frame: zoom, or look around with the mouse |

A touch screen is a device too: click the arrow beside a key, and choose **Tap**, **Swipe Left** or **Drag** under **Touch**. For a stick and buttons on the screen, see [Touch Controls](TouchControls.md).

For a direction, each key has a button in its row, such as **Up** or **Left**. Click it until it is right. A stick needs only one row, because it moves both ways.

## Change when it fires

Click a key, and set these under **Key**:

| Value | What it does |
| --- | --- |
| **Trigger** | When it counts: while the key is down, once when it goes down or up, or after a long press |
| **Dead Zone** | How far a stick must move. Raise it when a character walks by itself |
| **Scale** | Makes it stronger or weaker, such as a slower mouse |
| **Reverse** | Turns the direction around |

## When something is wrong

| You see | Do this |
| --- | --- |
| No action works in the game | Turn on its context. A **Player Control** in the scene turns on `Play` for you |
| The file is not used at all | Name it in **Edit > Settings > Scenes & Startup**, under **Input Actions** |
| A key in a menu also moves the player | Give the context of the menu a higher **Priority**, and turn on **Consume Input** for its actions |
| A changed key does nothing | Press **Play** again. The game reads the file when it starts |

## More

[Input](../Technical/Input.md) shows how code reads an action, and how players choose their own keys.
