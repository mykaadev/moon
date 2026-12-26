# Blending Poses

A 3D character often does more than one thing at a time: it walks and strikes, or it runs and is hit. You do not need a clip for each pair. An animation graph can mix the clips that you have.

This page needs a character with an [animation graph](AnimatedModels.md#decide-what-plays).

![An animation graph with the nodes Moves, Layer From Spine, Additive, LeftHand IK and Result in a row, and two slots that lead into them](Images/BlendingPoses-Graph.png)

| Node | What it is for |
| --- | --- |
| **Blend Space** | Goes from standing to walking to running as the speed grows |
| **Layer From Bone** | Strikes with the arms while the legs walk |
| **Additive** | Adds a movement on top, such as a hit |
| **Two Bone IK** | Brings a hand or a foot to a place, such as a door handle |
| **Blend** | Shows a pose between two animations, such as a walk and a tired walk |

The picture shows the graph `Characters/NsCharacterBlends` of the project Sandbox. To try it, open the scene `Animation/BlendedPoses` and press **Play**. `WASD` walks, `Shift` runs and the left mouse button strikes.

## Walk and run by speed

With one state for each clip, a character walks or runs. With a blend space, it also does all that is in between.

1. Open the state where the character moves, click **Add Node**, and select **Blend Space**.
2. Link it to **Result**.
3. In **Value**, choose the number that decides, such as *Speed*.
4. Press **+** beside **Points** for each clip. Choose its **Sequence**, and in **At** give the speed that fits to it.

![A blend space with the points Idle at 0, Walk at 130 and Run at 330. The preview shows the character at a speed of 236, between walking and running](Images/BlendingPoses-Space.png)

The strip **Blend Space** on the left shows the points. Orange points show now.

| To do this | Do this |
| --- | --- |
| See what shows between the points | Drag along the strip |
| Move a point | Drag the point |

The clips keep step: when the left foot is down in one, it is down in the other. For this, each clip must begin with the same foot.

**Smooth** is how long the character takes to follow when the value changes at once.

### Walk to all sides

A blend space can have two values. Use a value of the kind **Direction** that follows `Character.Velocity`: its X is how fast the character goes ahead, and its Y how fast it goes to the right. Then give each point both numbers, such as *0, 130* for a walk to the right. The strip becomes a square.

You can also choose a number in **Second Value** instead.

## Strike while it walks

**Layer From Bone** shows a second animation from one bone on. With the spine, the arms and the head belong to it, and the legs do not.

1. Add a **Layer From Bone** after your state machine. In **Bone**, choose the bone where the second animation starts, such as *Spine*.
2. Link your state machine to **Animation**.
3. Link the second animation to the pin below it. Use a **Slot** when your code starts it, and give the slot a name, such as *Arms*.

Nothing needs to be linked to that slot. While nothing plays there, all of the character shows the first animation.

```cpp
FPlayOver How;
How.Slot = "Arms";
LAnimatorsLibrary::PlayOver(GetEntity(), "Slash", How);
```

To try it without code, press **Play Over…** beside **Slot Arms** on the left.

**Keep Aim** is for aiming. The spine then faces where it does in the second animation, however the hips turn as it walks.

## Flinch from a hit

**Additive** does not replace the animation. It adds only what the second one changes, so a character that runs goes on running while it flinches.

![The character on the right bends back as the sword reaches it, while the left hand of the other one stays on the ball](Images/BlendingPoses-Hit.png)

1. Add an **Additive** node and link your animation to **Animation**.
2. Link a **Slot** to **Added**, named *Hits*.
3. Play the clip on that slot when something hits.

The clip must begin as the character stands, and come back to that. **From** says what counts as the movement:

| From | What is added |
| --- | --- |
| **Its Start** | All that the clip changes after its first moment |
| **Rest Pose** | All that is different from the model without an animation |

## Put a hand on something

**Two Bone IK** bends an arm so that the hand gets to a place, whatever the clip does. It works the same for a leg and its foot.

![The left hand of a character lies on a ball beside it](Images/BlendingPoses-Hand.png)

1. Add a value to the graph with the kind **Place**, such as *Ball*. It is a place in the scene.
2. Add a **Two Bone IK** as the last node before **Result**.
3. In **Bone**, choose the hand. The two bones above it bend.
4. In **Target**, choose your value.

Your code then says where the place is:

```cpp
LAnimatorsLibrary::SetPlace(GetEntity(), "Ball", Ball.ComputeWorldTransform().Location);
```

The value can also follow a property of a behavior by itself, as in Sandbox.

| Value of the node | What it does |
| --- | --- |
| **Target Bone** | For something that the character holds itself: a bone or a socket to go to, such as the second handle of a rifle. Leave **Target** empty |
| **Offset** | How far beside the target it gets to, so the hand lies on the ball and not in it |
| **Bend To** | Where the elbow or the knee points |

A place that is too far away gets a straight arm that points to it.

## Turn it on and off

All of these nodes but the blend space have a **Share**. It says how much of the node shows:

| Value of Share | What it does |
| --- | --- |
| **Most** | 1 for all of it, and 0.5 for half |
| **Value** | A flag that turns it on and off, or a number from 0 to 1. Empty when it always shows |
| **Smooth** | How long it takes to come and to go |

In Sandbox, the hand has the flag *Reaches* there. It is on while the ball is near, so the hand goes back when the character walks away.

## If something is wrong

| You see | Do this |
| --- | --- |
| A node is red | The reason stands on it |
| The feet slide in a blend space | The number in **At** does not fit to how fast the clip walks |
| The legs cross in a blend space | The clips begin with different feet. Change the clips |
| The strike also moves the legs | Choose a bone further up in **Bone** |
| The hit twists the character | The clip does not begin as the character stands. Try the other choice in **From** |
| The elbow bends to the wrong side | Set **Bend To** |
| The nodes do nothing | They need a set with a model. A character made of pictures has [Layers](CharactersInParts.md) instead |

## Next

- [Animation Graphs](AnimationGraphs.md): states, arrows and values
- [Animation](../Technical/Animation.md): values and slots from code
