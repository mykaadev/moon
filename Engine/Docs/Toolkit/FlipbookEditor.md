# Flipbook Editor

The Flipbook Editor makes a 2D animation: a run, a jump, a spinning coin. A flipbook shows pieces of one picture in turn, and the editor plays it while you change it.

![The Flipbook Editor: the play bar and the picture at the top, the timeline with its six frames below, and the values of the flipbook on the right](Images/Flipbook-Window.png)

| Part | What it is for |
| --- | --- |
| **Play bar**, at the top | Play the flipbook, go through it step by step, and compare frames |
| **Picture**, in the middle | See the frame large, with its number, its piece and the length of the flipbook |
| **Timeline**, below | Add, move, copy and delete frames |
| **Playback**, on the right | Set the texture, the speed and the order for the whole flipbook |
| **Chosen Frame**, on the right | Set the piece, the length and the event of one frame |

Each change is saved at once. `Ctrl Z` takes it back.

## Open it

Double-click a flipbook in the **Content Browser**. If you have none yet, make one.

## Make a flipbook

You need a texture with the poses of the animation, cut into pieces. To cut one, refer to [Cut a texture into pieces](../Technical/Rendering.md#cut-a-texture-into-pieces).

1. Double-click the texture in the **Content Browser**.
2. Click the first piece of the animation.
3. Hold `Shift` and click the last one. To add single pieces, hold `Ctrl` and click them.
4. Click **Create Flipbook of 6**. The button shows how many pieces you chose.

![Six pieces of the hero chosen in the texture, and the Create Flipbook of 6 button above the list of pieces](Images/Flipbook-ChoosePieces.png)

The new flipbook opens in its own tab and plays. It is in the folder of the texture, and its name comes from the first piece: *Hero_Run_0* gives *Hero_Run*.

## Set the speed

**Frames Per Second**, on the right, sets the speed. A run often looks right between 10 and 15.

The **0.5×**, **1×** and **2×** buttons only change the speed in this window, so that you can look closely. They do not change the flipbook.

## Hold a frame for longer

To hold one pose, such as the top of a jump, do not copy the frame. Give it more time:

1. Click the frame in the timeline.
2. Set **Length** on the right. `3` holds it for as long as three frames.

![The timeline, where the fourth frame is three steps wide and the second has a Footstep event under it](Images/Flipbook-Timeline.png)

## Change the frames

Click a frame first. The buttons beside **Add Frames** then change it:

| To do this | Do this |
| --- | --- |
| Add a pose after it | **Add Frames**, then the name of the piece |
| Add all pieces of the texture | **Add Frames > All Pieces** |
| Move it earlier or later | The two arrows |
| Copy it | `Ctrl D` |
| Delete it | `Del` |
| Show a different pose | **Piece**, on the right |

<img src="Images/Flipbook-AddFrames.png" width="420" alt="The Add Frames menu, with All 17 Pieces at the top and each piece of the texture below">

## Compare two poses

Turn on **Onion Skin** to see the frame before, faintly behind the one that shows. Then use `Left` and `Right` to go through the frames. If the body jumps from one frame to the next, you see it here.

Turn on **Bounds** to see the box of the piece in green, and its pivot as a dot. The pivot is the point that stays in one place. For a character, it belongs between the feet.

![The hero with the frame before faintly behind it, and the box of the piece around it](Images/Flipbook-OnionSkin.png)

## Choose how it ends

| For this | Set this |
| --- | --- |
| A run or an idle that goes on | **Loop** on |
| A jump or a hit that plays once and stays on its last frame | **Loop** off |
| A movement that goes there and back, such as a flag | **Play** to **Ping Pong** |
| The same movement backward | **Play** to **Reverse** |

## Tell your game when a frame starts

An event lets your game act on the exact frame, such as a sound when a foot touches the ground:

1. Click the frame.
2. Type a name in **Event**, such as `Footstep`.

<img src="Images/Flipbook-ChosenFrame.png" width="306" alt="The values on the right, with Playback and Chosen Frame">

The name shows under the frame in the timeline. To hear it in code, refer to [Hear when a frame starts](../Technical/Rendering.md#hear-when-a-frame-starts).

## Put it in a scene

Drag the flipbook from the **Content Browser** into the **Viewport**. You can also right-click it and select **Place in Scene**. The new entity has a **Sprite** component, which draws the picture, and a **Flipbook** component, which changes it.

**Speed** on the Flipbook component makes this one entity faster or slower.

## If something is wrong

| You see | Do this |
| --- | --- |
| *Frame 3 shows nothing: the texture has no piece named…* | The piece was deleted or has a new name. Click the frame and choose another **Piece** |
| *The pieces differ in size, so they stretch on a sprite* | Cut the texture with **Grid**, so that all pieces have one size |
| *The texture is not cut into pieces yet* | Click the magnifier beside **Texture** to find the texture, then double-click it and cut it |
| The character shakes while it plays | The pivots differ. Open the texture and give the pieces the same pivot |

## Shortcuts

| Keys | Action |
| --- | --- |
| `Space` | Play or pause |
| `Left`, `Right` | One frame back or on |
| `Ctrl D` | Copy the frame |
| `Del` | Delete the frame |
| `Ctrl Z`, `Ctrl Y` | Undo, or do again |

To go to any place, click the numbers above the frames, or drag along them.

## Next

- [2D Rendering](../Technical/Rendering.md): sprites, cameras and all values of the flipbook file
