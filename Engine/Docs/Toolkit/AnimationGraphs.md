# Animation Graphs

An animation graph decides what a character plays. You give it states such as *Idle*, *Walk* and *Attack*, and draw arrows between them that say when one becomes the other. Your game then gives only values such as a speed, or nothing at all.

![The window of an animation graph: the preview with its values on the left, the states and the arrows between them in the middle, and the rules of the chosen arrow on the right](Images/AnimationGraphs-Window.png)

| Part | What it is for |
| --- | --- |
| **Preview**, at the top left | See the character play what the graph decides |
| **Values** | Try it out: set a speed, turn the direction, fire a trigger |
| **Arrows Out** | See which arrows lead on from here, and what each one waits for |
| **Sequences** | Drag an animation into the graph |
| **Graph**, in the middle | The states and the arrows |
| **Values**, on the right | Change what is chosen, or the whole graph when nothing is chosen |

What plays now is lit in orange. Each change is saved at once. `Ctrl Z` takes it back.

## Make an animation graph

You need an [animation set](AnimationSets.md) first, as it holds the animations.

1. Right-click an empty place in the **Content Browser** and select **Animation Graph**.
2. Double-click it.
3. On the right, choose your set in **Set**.

### Give it values

A value is something that the arrows can ask about. Press **+** beside **Values** for each one:

<img src="Images/AnimationGraphs-New.png" width="308" alt="The values of an animation graph: the number Speed and the direction Way follow the velocity of the body, and Attack is a trigger">

| Kind | What it is for |
| --- | --- |
| **Number** | An amount, such as a speed or the health |
| **Flag** | Yes or no, such as *on the ground* |
| **Trigger** | Something that happens once, such as an attack. An arrow uses it up |
| **Text** | A word, such as the weapon in the hand |
| **Direction** | Where something points, such as where the character walks |
| **Place** | A place in a 3D scene, such as a door handle that a hand goes to |

In **Follows**, pick a property, and the value is always what that property is. Here *Speed* follows the velocity of the body. The character then walks when it moves, and you write no code for it.

**Hold** says how long a trigger waits for an arrow, in seconds.

## Add the states

A new graph has a state machine named **Moves**. What it shows goes through **Slot** and **Set Direction** to **Result**, which is what the character shows. Double-click **Moves** to open it.

Drag a sequence from the list on the left into the graph. It becomes a state that plays it:

![The sequence Walk is dragged into the graph, beside the state Idle](Images/AnimationGraphs-Drag.png)

The state **Entry** says where it starts, so draw an arrow from it to the first state.

## Draw the arrows

Drag from the **edge** of a state to another state. Drag its middle to move it.

![An arrow is drawn from the edge of Idle to Walk](Images/AnimationGraphs-Arrow.png)

The new arrow is chosen. On the right, press **+** beside **Rules** and say when it is taken:

![The arrow from Walk to Idle is chosen, and its rule on the right says that Speed is at most 5](Images/AnimationGraphs-Rule.png)

When an arrow has several rules, all of them must be true. For anything else, choose **Any Of**, **All Of** or **Not** as the rule.

| Value of the arrow | What it does |
| --- | --- |
| **Rules** | When it is taken |
| **At the End** | It is taken when the animation is over, such as after an attack |
| **Priority** | When two arrows could be taken, the higher number wins |
| **Between** | A sequence that plays on the way, such as getting up |
| **May Restart** | From **Any State**, it can start the state again that plays already |

An arrow that says nothing is never taken. It gets red, and the reason stands on it:

![The arrow from Attack to Idle is red: it is never taken, so give it a rule or turn on At the End](Images/AnimationGraphs-Problem.png)

### Start something from everywhere

An attack can start while the character stands and while it walks. You do not need an arrow from each state:

1. Click **Add Node** and select **Any State**.
2. Draw one arrow from it to **Attack**, with the rule *Attack*.
3. Draw an arrow from **Attack** back to **Idle**, and turn on **At the End**.

![Any State leads to Attack, and Attack leads back to Idle at the end](Images/AnimationGraphs-AnyState.png)

### Share a rule

When several arrows ask the same, add a **Conduit** and lead them through it. An arrow passes it only when its rules are true, and when an arrow out of it can be taken too.

## Try it out

Set the values on the left, and the preview does what your character would do in the game. **Fire** fires a trigger, and **Play Over…** plays a sequence over the graph.

<img src="Images/AnimationGraphs-Preview.png" width="250" alt="The preview at a speed of 120: the character walks, and the arrows out say that Speed must be at most 5 and that Attack is false">

When it does not do what you want, look at **Arrows Out**. Each line says what the arrow waits for and what the value is now, such as *Speed ≤ 5 (120 now)*.

These values are only for the preview. They do not change the graph.

## Turn the character

1. In the bar, click **Animation Graph** to go back to the top.
2. On **Set Direction**, pick your direction in the field **Direction**.

![Moves leads to Slot, then to Set Direction with the direction Way, then to Result](Images/AnimationGraphs-Direction.png)

Drag the point under **Values** to turn the character. While the direction is zero, it looks where it did before, so it does not turn when it stops.

## Play something over it

Not everything needs a state. For a wave or a reaction to a hit, your code can play one sequence over all the rest:

```cpp
LAnimatorsLibrary::PlayOver(GetEntity(), "Wave");
```

The **Slot** node is where that happens. It shows what is linked to it, until something plays over it. Then the graph shows again.

To try it out, click **Play Over…** beside **Slot** on the left and choose a sequence. The **X** ends it early.

![Attack plays over the slot in the preview: the node Slot is lit, and Moves is not](Images/AnimationGraphs-Slot.png)

What lies before the slot goes on unseen. A walk is a few steps further when it shows again.

For several slots, give each **Slot** node a name. [Animation](../Technical/Animation.md#play-something-over-a-graph) shows how code picks one.

## Put something else into a state

Double-click a state to see what it shows. You can put other nodes there, or at the top of the graph:

| Node | What it does |
| --- | --- |
| **Play** | Plays an animation. **Speed Value** makes it faster with a value, such as steps that fit the speed |
| **Random** | Shows one of its inputs, and chooses again each time that its sequence is over |
| **Select** | Shows the first input whose rules are true |
| **Set Direction** | Turns the character while the state plays |
| **State Machine** | Has states of its own, such as *Stand* and *Aim* in *Attack* |
| **Slot** | Lets code play a sequence here |
| **Layers** | Gives a part of the character something of its own. Refer to [Characters in Parts](CharactersInParts.md) |
| **Use Result** | Shows the same as a state machine or a slot on a level above |

A character with a model also has **Blend Space**, **Blend**, **Layer From Bone**, **Additive** and **Two Bone IK**. Refer to [Blending Poses](BlendingPoses.md).

### Do not do the same each time

A character that waits looks better when it sometimes scratches its head. Link its sequences to a **Random** node:

![Play Idle and Play Walk lead to the two choices of Random, and the second one is lit](Images/AnimationGraphs-Random.png)

To add an input, press **+** beside **Choices** on the right. **Weight** says how often a choice comes: with *9* and *1*, the second one comes about one time in ten.

### Choose between looks of the same state

A tired character walks in another way, but it is still in *Walk*. Use a **Select** node for that, so that you do not need a second state with all its arrows:

![Play Idle leads to the choice Tired of Select, and Play Walk leads to Otherwise, which is lit](Images/AnimationGraphs-Select.png)

Give each choice its rules on the right. The first one whose rules are true shows, and **Otherwise** shows when there is none.

**Others** says what an input does while another one shows: it starts anew later, goes on unseen, or waits where it is.

## Use it in a scene

Drag the graph from the **Content Browser** into the **Viewport**. The new entity has a **Sprite** and an **Animator** that plays the graph. For each other layer of the set, a sprite lies under it.

For a character that you have already, pick the graph in **Graph** of its **Animator**.

A value that follows no property gets what your code gives it:

```cpp
LAnimatorsLibrary::Fire(GetEntity(), "Attack");
```

[Animation](../Technical/Animation.md#let-a-graph-decide) shows the rest.

## Watch it in the game

1. Click **Play**.
2. Choose the character in the **Outliner**.
3. Open its graph.

The window now shows this character. Its state and the last arrow are lit, and **Arrows Out** says why it does not go on. You can fire its triggers from here.

![The game runs, and the window shows the state Walk of the entity Scout, with its values](Images/AnimationGraphs-Live.png)

## Change it from a script

All [commands for graphs](../Technical/CommandLine.md#commands-for-prefabs-and-assets) work on an animation graph. These are for a character while the game runs:

| Command | What it does |
| --- | --- |
| `animation.show` | Lists its state, its values and its arrows out |
| `animation.set` | Changes a value |
| `animation.go` | Goes to a state |
| `animation.play` | Plays a sequence over a slot |

## If something is wrong

| You see | Do this |
| --- | --- |
| *Nothing plays yet* in the preview | The state machine has no states, or no arrow leads out of **Entry** |
| The character stays in a state | Look at **Arrows Out** to see what it waits for |
| It goes back and forth between two states | Both rules are true at the same time. Write *more than 5* for one and *at most 5* for the other |
| An attack comes too late | The trigger waited. Make its **Hold** shorter |
| An attack is lost | No arrow was there in time. Make **Hold** longer, or start it from **Any State** |
| `Play` in your code does nothing | The **Animator** has a graph, and that decides. Fire a trigger, or use `PlayOver` |
| `PlayOver` in your code does nothing | The graph has no **Slot** node with that name, or nothing leads from it to **Result** |

## Next

- [Animation Sets](AnimationSets.md): add animations, sounds and the boxes of hits
- [Characters in Parts](CharactersInParts.md): attack with the arms while the legs walk
- [Graph Editor](GraphEditor.md): choose, copy, find and tidy
- [Animation](../Technical/Animation.md): give values from code, and add your own nodes
