# Characters in Parts

A 2D character can be made of parts, such as a body, arms and a weapon. Each part is a sprite of its own. The character can then attack with its arms while its legs walk, and hold an axe today and a sword tomorrow, without a new drawing for each mix.

![The graph of a character in parts: the legs walk while the arms attack, and the node Layers puts them together](Images/CharactersInParts-Window.png)

This guide builds on [Animation Sets](AnimationSets.md) and [Animation Graphs](AnimationGraphs.md). The finished character is in `Characters/Parts` of the Sandbox project.

## Draw the parts

Draw one sheet for each part:

- Draw the parts where they are on the character, on pieces of the same size. Then you never have to move them into place.
- Give the pieces of all sheets the same pivot, between the feet.
- Leave out of the body what is on another part. A body that still has its arms shows four of them.
- Draw what lies under a part too, such as the chest behind an arm.

A part does not need each animation. Where it has none, it does not show.

## Put them into one set

1. Open the sheet of the body and click **Make Animations…**. This makes the set.
2. Open the sheet of the arms and click **Make Animations…**.
3. In **Add To**, choose the set. In **Layer**, type `Arms`.
4. Do the same for the weapon.

The set now has a row of pictures for each layer:

![An animation set with three rows of pictures: Body, Arms and Weapon](Images/CharactersInParts-Set.png)

### Choose what is in front

Each layer lies in front of those before it in **Layers**. This is not right for each direction: when the character walks up, its back is to you, and the weapon belongs behind it.

Click that one picture and set its **Order**:

<img src="Images/CharactersInParts-Order.png" width="308" alt="The values of one picture of the weapon, with the Order -2">

| Order | Where the picture lies |
| --- | --- |
| `0` | In its place |
| `1` | In front of the next layer |
| `-1` | Behind the layer before it |
| `-2` | Behind the two layers before it |

## Put the character in a scene

Drag the set or its graph from the **Content Browser** into the **Viewport**. The entity shows the first layer. For each other layer, it has a child with a **Sprite** and an **Animation Layer**:

![A character in a scene. In the Outliner, it has the children Arms and Weapon](Images/CharactersInParts-Scene.png)

The game draws all parts as one. When two characters stand close together, the arms of the one behind do not show over the one in front.

## Change the weapon or the clothes

A skin is another set that dresses the character. It needs only what is different, such as the pictures of an axe on the layer *Weapon*.

1. Choose the character in the scene.
2. In its **Animator**, click the row that ends in **More**, then press **+** beside **Skins**.
3. Type the name of the **Layer** and pick the **Set**.

![The character holds an axe, because Skins has the set ScoutAxe for the layer Weapon](Images/CharactersInParts-Skin.png)

An empty **Layer** takes all pictures that the skin has. When several skins have the same picture, the last one shows. Where a skin has no picture, the character keeps its own.

In the game, your code does the same with one line:

```cpp
LAnimatorsLibrary::Dress(GetEntity(), "Weapon", AxeSet);
```

## Attack while the legs walk

For this, the arms need states of their own.

### Give the legs and the arms a state machine

1. Make a graph for the set. Rename **Moves** to `Legs`, and give it the states *Idle* and *Walk*.
2. At the top of the graph, click **Add Node** and select **State Machine**. Name it `Arms`.
3. Give *Arms* two states: *Free* for when the arms do nothing of their own, and *Attack*.
4. Draw an arrow from *Free* to *Attack* with the rule *Attack*, and one back with **At the End** on.

![The states of the arms: Entry leads to Free, the trigger Attack leads to Attack, and at the end it goes back to Free](Images/CharactersInParts-Arms.png)

### Let free arms follow the legs

While the arms are free, they do what the legs do. Do not build that a second time:

1. Double-click *Free* to open it.
2. Click **Add Node** and select **Use Result**.
3. In **Of**, pick `Legs`, and link the node to **Result**.

![In the state Free, the node Use Legs leads to Result](Images/CharactersInParts-UseResult.png)

The arms now swing in step with the legs, also right after an attack.

### Put them together

1. At the top of the graph, click **Add Node** and select **Layers**.
2. On the right, add a line for each layer that follows the arms: *Arms* and *Weapon*.

   <img src="Images/CharactersInParts-LayersNode.png" width="308" alt="The values of the node Layers: Arms and Weapon">

3. Link *Legs* to **All Others**, and *Arms* to the two other pins.
4. Link **Layers** to what comes next, such as **Set Direction**.

![Legs leads to All Others of the node Layers, Arms leads to Arms and Weapon, and Layers leads to Set Direction and Result](Images/CharactersInParts-Layers.png)

Try it: set a speed on the left and click **Fire** beside *Attack*. The preview says *Walk, Attack*, which is the state of the legs and the state of the arms.

A layer whose pin has no link does the same as **All Others**.

### The short way, from code

When your code decides about attacks, you do not need states for the arms. Put a **Slot** between *Legs* and the pins of the arms, and name it `Arms`. Then play the attack over it:

```cpp
FPlayOver How;
How.Slot = "Arms";
LAnimatorsLibrary::PlayOver(GetEntity(), "Attack", How);
```

## If something is wrong

| You see | Do this |
| --- | --- |
| A part is missing in the scene | The character has no child for that layer. Add one with a **Sprite** and an **Animation Layer** that names the layer, or drag the set into the scene again |
| The parts do not fit together | The pivots or the sizes of the pieces differ. Make them the same in all sheets |
| The weapon is in front when the character looks away | Set the **Order** of that picture to a number below 0 |
| *The animation set has no layer called …* | The node **Layers** names a layer that the set does not have. Pick another one |
| The arms stand still while the legs walk | *Free* plays *Idle*. Use **Use Result** instead |
| A skin changes nothing | It has no pictures for that **Layer**, or the names of its sequences are not the same |

## Next

- [Animation Graphs](AnimationGraphs.md): states, arrows and rules
- [Animation Sets](AnimationSets.md): sounds and the boxes of hits
- [Animation](../Technical/Animation.md#characters-in-parts): the same from code
