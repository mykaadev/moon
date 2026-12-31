# Animation Sets

An animation set holds everything that a character can play, by name: Idle, Walk, Attack. This page shows it for a 2D character. For a 3D one, refer to [Animated Models](AnimatedModels.md). Each animation can have a picture for each direction, sounds, and boxes that say where a sword hits. In the game, you say *Walk*, and the character shows the right picture.

![The window of an animation set: the sequences on the left, the character in the middle with its box, the pictures for each direction and the notifies below, and the values on the right](Images/AnimationSets-Window.png)

| Part | What it is for |
| --- | --- |
| **Sequences**, on the left | The animations by name. The number says in how many directions each one is drawn |
| **Preview**, in the middle | See the character play, turn it, and place its boxes |
| **Pictures**, below | Choose the flipbook for each direction and each layer |
| **Notifies**, at the bottom | Set what happens during the animation, such as a sound |
| **Values**, on the right | Change what is chosen: a notify, a picture, the sequence and the set |

Each change is saved at once. `Ctrl Z` takes it back.

## Make a set from a sheet

A sheet is one picture with all the poses of a character. The quickest way to a set is a sheet whose rows are the animations: one row walks to the right, the next one walks down.

1. Double-click the texture in the **Content Browser**, and cut it into pieces. Refer to [Cut a texture into pieces](../Technical/Rendering.md#cut-a-texture-into-pieces).
2. Click an empty place, so that no piece is chosen.
3. Click **Make Animations…** above the list of pieces.

![A sheet that is cut into nine rows, with the Make Animations button above the list of its pieces](Images/AnimationSets-Sheet.png)

The window shows each row of the sheet:

<img src="Images/AnimationSets-Make.png" width="462" alt="The Make Animations window: the order of the rows at the top, then each row with its picture, its direction, its name and Loop">

4. In **Rows of an Animation**, choose the directions in the order of your sheet. For one row for each animation, choose **One Row**.
5. Give each row its name. Rows with the same name are the directions of one animation. An empty name leaves the row out.
6. Click the arrow of a row if it looks another way.
7. Turn **Loop** off for an animation that plays once, such as an attack.
8. Click **Make 9 Flipbooks**. The button shows how many it makes.

The set opens and plays. If the names of your pieces already say it, such as *Scout_Walk_Side_0*, the window fills in the names and the directions for you.

Your sheet needs only one side. While **Mirror the Missing Side** is on, left shows the pictures of right the other way around.

You can also start with an empty set: right-click an empty place in the **Content Browser** and select **Animation Set**. Then drag flipbooks from the **Content Browser** onto the list of sequences.

## Look at it from all sides

Drag the blue point on the ring to turn the character. Each dot on the ring is a direction that the animation is drawn in.

![The character walks to the left, and the point on the ring is on the left](Images/AnimationSets-Ring.png)

To look closely, play it at **0.25×**, or pause it and go from frame to frame with `Left` and `Right`. This does not change the set.

## Change a picture

Click a picture to see its values on the right. To show another flipbook, drag one onto the picture. The right button has more:

<img src="Images/AnimationSets-Pictures.png" width="560" alt="The pictures for four directions of Body and Weapon, and the menu of one: Open Flipbook, Mirror, Fill the Other Side Mirrored, Clear">

| Item | What it does |
| --- | --- |
| **Open Flipbook** | Opens the [Flipbook Editor](FlipbookEditor.md), to change the frames and their speed |
| **Mirror** | Shows the picture the other way around. An **M** marks it |
| **Fill the Other Side Mirrored** | Gives the opposite direction the same picture, mirrored |
| **Clear** | Takes the picture out. The direction then shows the nearest one that has a picture |

To draw an animation in more directions, set **Directions** of the sequence, such as `8`. The first direction is right, and the others follow counterclockwise.

## Make something happen at a moment

A notify is something that happens at a time of the animation, such as the sound of a step.

1. Click the numbers above the rows, where it should happen.
2. Click **Add Notify** and choose what happens.
3. Set its values on the right.

<img src="Images/AnimationSets-AddNotify.png" width="480" alt="The Add Notify menu with Box, Name, Play Effect, Play Sound, Spawn Prefab and Turn On or Off">

| Notify | What it does |
| --- | --- |
| **Name** | Tells your game the name, such as `Footstep` |
| **Play Sound** | Plays a sound |
| **Play Effect** | Plays an [effect](Effects.md) once, such as dust under the feet |
| **Spawn Prefab** | Puts a prefab into the world, such as dust under the feet |
| **Turn On or Off** | Shows an entity and lets it run, or hides and stops it |
| **Box** | Is a place on the character for a while, such as the reach of a sword |

![The notifies of the attack: a red range named Hit, and a sound under it](Images/AnimationSets-Timeline.png)

Drag a notify to move it, or drag the end of a range to make it longer. It stops at each frame. Hold `Alt` to put it between two frames. You can also double-click an empty place in the rows to add one there.

Your project can add its own, and they are in the same menu. Refer to [Actions](../Technical/Actions.md#add-your-own-action).

## Say where a hit counts

1. Add a **Box** at the frame where the sword comes down.
2. Drag its end to the frame where the hit is over.
3. Drag the box in the preview to its place, and drag its corner to set its size. You can also type both on the right.

<img src="Images/AnimationSets-Box.png" width="500" alt="The character swings its sword, and an orange box named Hit covers the reach of the sword">

<img src="Images/AnimationSets-NotifyFields.png" width="306" alt="The values of the box: when it starts, how long it stays, its name, its middle and its size">

The box turns with the character: when it looks left, the box is on the left. Your game asks for the boxes that are there now. Refer to [Animation](../Technical/Animation.md#play-a-sequence).

## Draw a character in parts

A character can have layers, such as a body and a weapon, each with its own flipbooks. All layers play at the same time.

The easiest way is one sheet for each layer:

1. Make the set from the sheet of the body.
2. Open the sheet of the weapon and click **Make Animations…**.
3. In **Add To**, choose the set. In **Layer**, type `Weapon`.

To add a layer by hand, press **+** beside **Layers** on the right.

[Characters in Parts](CharactersInParts.md) shows how to draw the parts, how to give a character another weapon, and how the arms attack while the legs walk.

## Make another set that is almost the same

A second character with an axe instead of a sword does not need all of it again. Make a new set and choose the first one as its **Base**. It then has everything of the base, and you change only what is different.

![A set with the Base Scout: the body and the notifies come from the base, and the weapon is an axe](Images/AnimationSets-Base.png)

A change in the base also changes this set. The pictures and notifies that you give the set itself stay its own.

## Put the character in a scene

Drag the set from the **Content Browser** into the **Viewport**.

![The character in a top-down scene, chosen, with its values on the right](Images/AnimationSets-Scene.png)

The new entity has a **Sprite** and an **Animator**. For each other layer, a sprite lies under it. On the **Animator**, choose the **Sequence** that it plays and where it looks with **Facing**. You see both at once, also while the game is stopped.

To play *Walk* when the character walks, make an [animation graph](AnimationGraphs.md).

## If something is wrong

| You see | Do this |
| --- | --- |
| *… is not cut into pieces yet. Open it and slice it first* | Cut the texture first, then click **Make Animations…** again |
| **Make Animations…** is not there | A piece is chosen. Click an empty place of the picture |
| A yellow triangle beside a sequence | Point at it. It says what is missing, such as a flipbook that is gone |
| *Only a flipbook can show here* | You dropped a texture. Make a flipbook of its pieces first |
| The character jumps when it turns | The pivots of the pieces differ. Give them the same pivot, between the feet |
| The attack starts again and again | Turn **Loop** of the sequence off |

## Shortcuts

| Keys | Action |
| --- | --- |
| `Space` | Play or pause |
| `Left`, `Right` | One frame back or on |
| `Ctrl D` | Copy the notify |
| `Del` | Delete the notify |
| `Ctrl Z`, `Ctrl Y` | Undo, or do again |

## Next

- [Animation Graphs](AnimationGraphs.md): decide which sequence plays, and when
- [Characters in Parts](CharactersInParts.md): body, arms and weapon, each on its own
- [Animated Models](AnimatedModels.md): the same for a 3D character
- [Animation](../Technical/Animation.md): play sequences from code, hear notifies and use the boxes
- [Flipbook Editor](FlipbookEditor.md): change the frames of one animation
