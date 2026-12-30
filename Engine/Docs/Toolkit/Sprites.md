# Sprites

One picture often holds many small ones: every pose of a character, or all the trees of a forest. In the tab of a texture you cut it into pieces, and give each piece a name.

![The texture Hero in its tab, cut into 17 pieces. A table below it lists them](Images/Sprites-Cut.png)

The picture shows `Sprites/Hero` of the project Sandbox.

## Cut a picture

1. Drag a `.png` file into the **Content Browser**.
2. Double-click it. It opens in its own tab.
3. Choose how to cut, at the top left:

| Way | Use it when |
| --- | --- |
| **Grid** | All pieces have the same size. Set **Cell Size** on the right first |
| **Auto** | The pieces have different sizes, with empty space between them |
| **By Hand** | You want one more piece. Drag a box around it |

4. For the first two, click **Slice Picture**.

For pixel art, turn on **Sharp Pixels**, so that the pixels keep their hard edges.

You can cut again at any time. The pieces keep their names, and so do the sprites that use them.

## Name the pieces

Click a piece in the picture or in the table. Its values are on the right, under **Chosen Piece**.

![The six pieces of the run are chosen, in the picture and in the table](Images/Sprites-Chosen.png)

| Value | What it does |
| --- | --- |
| **Name** | The name that sprites and code use |
| **Position**, **Size** | Its box in the picture, in pixels |
| **Pivot** | The point that sits at the place of the entity. **Bottom** is good for characters: their feet stay on the ground |

Hold `Shift` and click for all pieces from one to another, or `Ctrl` for one more. The buttons **Bottom**, **Center** and **Top Left** then set the pivot of all of them.

The wheel zooms, the middle button moves the picture, and `F` shows all of it.

## Use them

| To | Do this |
| --- | --- |
| Put pieces into the scene | Choose them, and click **Place in Scene** |
| Make an animation | Choose its pieces, and click **Create Flipbook** |
| Make all animations of a character at once | Click **Make Animations…**. See [Animation Sets](AnimationSets.md) |

![The flipbook of the run, with its six frames on a timeline](Images/Sprites-Flipbook.png)

[Flipbook Editor](FlipbookEditor.md) shows how to change an animation.

## Let light fall on it

A flat picture can look round under a lamp. Set **Normal Map** to a second picture that says where each pixel faces. See [2D Rendering](../Technical/Rendering.md#give-a-sprite-bumps).

## When something is wrong

| You see | Do this |
| --- | --- |
| The picture is blurry | Turn on **Sharp Pixels** |
| Pieces cut through a pose | The **Cell Size** is not right, or the sheet has **Spacing** or an **Offset** |
| There are empty pieces | Turn on **Skip Empty**, and cut again |
| The character jumps while it moves | The pieces have different pivots. Choose all of them, and click **Bottom** below **Pivot** |
| A sprite is too large or too small | Set **Size of a Pixel**. It is the same for all sprites of this picture |

## More

[2D Rendering](../Technical/Rendering.md) explains all that sprites can do.
