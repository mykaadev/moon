# Sound

A bell on a square, a dripping hall and a radio in a hut should not sound as if they stood beside your ear. Give a sound a place in the scene, and the engine does the rest: distance and walls make it softer, it comes through the open door, big rooms ring, and far walls throw it back.

![A square with a bell, a stone hall, a wooden hut and a pool](Images/Sound-Rooms.png)

The picture shows the scene `Audio/Rooms` of the project Sandbox. Open it and press **Play**. `WASD` walks and `Shift` runs. Listen how the bell changes when you walk into the hall.

## Put a sound in the scene

1. Select an entity, such as a radio.
2. Click **Add Component** and choose **Sound**.
3. In **Sound**, select your `.wav` or `.ogg` file. To add one, drag it from the Explorer into the **Content Browser**.

![The values of a Sound in the Details panel](Images/Sound-Details.png)

| Value | What it does |
| --- | --- |
| **Volume** | How loud it is. 1 is as recorded |
| **Near** | Up to here it is as loud as it can be |
| **Far** | Beyond here nobody hears it |
| **Plays** | Off: it waits until a flow or your code turns it on |
| **Loops** | Off: it plays one time |
| **Everywhere** | On: as loud wherever you are, for music |

## See what you hear

In the viewport, open **Show > World** and turn on **Sounds**. Then press **Play**.

![The lines of the sounds between the bell, the walls and the character](Images/Sound-Lines.png)

| Color | Meaning |
| --- | --- |
| Blue | How far a sound carries |
| Green | The way that it takes to you, such as through the door |
| Red | A wall is in between, so you hear it dull |
| Yellow | A wall throws it back |

If you hear a sound through a wall as if the wall was not there, the wall has no collider.

## Say what a wall is made of

A room of tiles rings, and one with curtains does not.

1. Select the wall. To do all the walls of a house at once, select the entity that they are under.
2. Click **Add Component** and choose **Sound Surface**.

| Material | Absorbs | Lets Through |
| --- | --- | --- |
| Tiles, stone | 0.02 | 0.05 |
| Wood | 0.15 | 0.3 |
| Curtain, carpet | 0.6 | 0.8 |

## Choose who hears

The camera hears. When it is far behind or above the character, add a **Sound Listener** to the character. Set its **Offset** to the head, such as `(0, 0, 160)`.

## Make water or a cave

A **Sound Room** is a box in which sounds ring as you say.

1. Add an empty entity, and click **Add Component**, then **Sound Room**.
2. Set **Size** until the box fills the pool or the cave.
3. For water, add a **Muffle** to **Effects**.

| | Decay | Amount | Brightness |
| --- | --- | --- | --- |
| A small room | 0.5 | 0.15 | 0.5 |
| A hall | 2 | 0.3 | 0.5 |
| A cathedral | 6 | 0.4 | 0.6 |
| Under water | 1.2 | 0.25 | 0.2 |

## In a 2D game

All of this works in a 2D scene as well. **Collider 2D** makes the walls. A sound at the right of the picture is at the right, and a stack of crates muffles what is behind it.

![A street at night in 2D, with the line of a radio that goes around a stack of crates](Images/Sound-Flat.png)

The gray marks are the walls that the listener has around it. The picture shows the scene `Lights/Street2D` of the project Sandbox.

## Change everything at once

Select **World Settings** and open **Sound**.

| Value | What it does |
| --- | --- |
| **Walls Count** | Off: walls do nothing in this scene |
| **Rooms** | How loud rooms ring. 0 is not at all |
| **Echoes** | How loud far walls answer |
| **Doppler** | How much a sound changes its tone as it passes by |
| **Buses** | Effects for many sounds, such as **Radio** for a voice in a helmet |

To set how loud the music and the effects are, use **Window > Debug > Audio Mixer**.

To play sounds from code, see [Audio](../Technical/Audio.md).
