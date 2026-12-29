# Animated Models

A 3D character is a model with bones, and clips that move them: Idle, Walk, Run. An animation set gives your game these clips by name, and an animation graph decides which one plays. Both are the same tools as for a 2D character.

![The window of a set with a model: the sequences on the left, the model as it walks in the middle, the notifies below, and the values on the right](Images/AnimatedModels-Set.png)

## Bring the character in

Drag a `.glb` file with the character into the **Content Browser**. Its bones and its clips come with it. Export all clips of the character into the one file, each with a name.

## Make the set

1. Right-click the model in the **Content Browser**.
2. Select **Make Animation Set**.

<img src="Images/AnimatedModels-Make.png" width="300" alt="The menu of a model, with Make Animation Set">

The set opens, with a sequence for each clip. **Loop** is on for each clip that ends as it begins, such as a walk. Look through the list, and change **Loop** where you want it another way.

You can also drag a model onto the list of an empty set.

## Look at it closely

| To do this | Do this |
| --- | --- |
| Turn the view | Drag with the left button |
| Move the view | Drag with the right button |
| Come nearer | Turn the wheel |
| See all of the model again | Press `F` |
| Play or pause | Press `Space` |
| Go a little back or on | Press `Left` or `Right` |

Turn on **Bones** to see how the bones move:

<img src="Images/AnimatedModels-Bones.png" width="500" alt="The model from the side as it runs, with orange lines between its bones">

## Add more clips later

- **The model has new clips.** Export the file again and replace the old one. The button **Add 2 Clips** then appears below the list, with the number of clips that no sequence plays yet.
- **The clips are in another file.** Drag that model onto the list. Its clips play on your character. The bones of both need the same names.

To play another clip in a sequence, choose it in **Clip** on the right. **Clip From** is the model that has it, and is empty for the model of the set.

## Make something happen at a moment

Notifies work as for a 2D character. For the sound of a step, click the numbers where the foot comes down, click **Add Notify**, and select **Play Sound**. Refer to [Animation Sets](AnimationSets.md#make-something-happen-at-a-moment).

## Decide what plays

Right-click an empty place in the **Content Browser**, select **Animation Graph**, and choose your set in **Set**. [Animation Graphs](AnimationGraphs.md) shows how to make states and arrows. The preview shows your model.

![A graph with the states Idle, Walk, Run, Air and Slash. The speed of the preview is 300, and Run is lit](Images/AnimatedModels-Graph.png)

For a character with a [Character](../Technical/Gameplay.md#character) component, let the values follow it. Then you need no code to make it walk:

| Value | **Kind** | **Follows** | **Start** |
| --- | --- | --- | --- |
| *Speed* | Number | `Character.Velocity` | |
| *OnGround* | Flag | `Character.bOnGround` | `true` |

**Start** is what the value is before the game runs. Without `true` there, the character would hang in the air in the editor.

An arrow goes from one pose to the next, and **Blend** says how long that takes. Use a short time, such as *0.08 s*, for a strike, and a longer one, such as *0.2 s*, to stop walking.

## Put a sword in its hand

1. Drag the graph into the **Viewport**. This makes an entity with the model and an **Animator**.
2. Drag the sword onto that entity in the **Outliner**, so that it lies under it.
3. Click **Add Component** on the sword and select **Attach to Bone**.
4. In **Bone**, choose the bone of the hand.

![A sword in the hand of a character. Its Attach to Bone has the bone Grip](Images/AnimatedModels-Hand.png)

The place of the sword is now relative to the hand. Set its **Location** and **Rotation** to 0, and then change them until it lies right. It follows the hand in each clip.

A model can have sockets: empty objects under a bone, such as *Grip* in the picture. They are in the same list. Put one where the thing goes, and the sword fits at once.

## If something is wrong

| You see | Do this |
| --- | --- |
| **Make Animation Set** is grey | The game runs. Stop it first |
| *… has no clips, so there is nothing that it can play* | Export the model with its animations |
| *The model has no clip called …* | The clip has another name now. Choose it again in **Clip** |
| *The clip moves no bone of the model* | The clip is from a model whose bones have other names |
| The feet slide | The clip is too slow or too fast for how the character walks. Change **Walk Speed** of the **Character**, or **Speed** of the **Play** node |
| The strike starts again and again | Turn **Loop** of the sequence off |

## Next

- [Blending Poses](BlendingPoses.md): walk and strike at once, flinch from a hit, reach for things
- [Animation Graphs](AnimationGraphs.md): states, arrows and values
- [Animation](../Technical/Animation.md): play sequences and change values from code
- [3D Rendering](../Technical/Rendering3D.md#put-a-thing-in-a-hand): more about things in hands
