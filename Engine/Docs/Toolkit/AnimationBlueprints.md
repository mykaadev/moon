# Animation Blueprints

An animation blueprint decides what a character plays. You give it states such as *Idle*, *Walk* and *Attack*, and draw arrows between them that say when one becomes the other. Your game then gives only values such as a speed, or nothing at all.

![The window of an animation blueprint: the preview with its values on the left, the states and the arrows between them in the middle, and the rules of the chosen arrow on the right](Images/AnimationBlueprints-Window.png)

| Part | What it is for |
| --- | --- |
| **Preview**, at the top left | See the character play what the blueprint decides |
| **Values** | Try it out: set a speed, turn the direction, fire a trigger |
| **Arrows Out** | See which arrows lead on from here, and what each one waits for |
| **Sequences** | Drag an animation into the graph |
| **Graph**, in the middle | The states and the arrows |
| **Values**, on the right | Change what is chosen, or the whole blueprint when nothing is chosen |

What plays now is lit in orange. Each change is saved at once. `Ctrl Z` takes it back.

## Make a blueprint

You need an [animation set](AnimationSets.md) first, as it holds the animations.

1. Right-click an empty place in the **Content Browser** and select **Animation Blueprint**.
2. Double-click it.
3. On the right, choose your set in **Set**.

### Give it values

A value is something that the arrows can ask about. Press **+** beside **Values** for each one:

<img src="Images/AnimationBlueprints-New.png" width="308" alt="The values of a blueprint: the number Speed and the direction Way follow the velocity of the body, and Attack is a trigger">

| Kind | What it is for |
| --- | --- |
| **Number** | An amount, such as a speed or the health |
| **Flag** | Yes or no, such as *on the ground* |
| **Trigger** | Something that happens once, such as an attack. An arrow uses it up |
| **Text** | A word, such as the weapon in the hand |
| **Direction** | Where something points, such as where the character walks |

In **Follows**, pick a property, and the value is always what that property is. Here *Speed* follows the velocity of the body. The character then walks when it moves, and you write no code for it.

**Hold** says how long a trigger waits for an arrow, in seconds.

## Add the states

A new blueprint has a state machine named **Moves**, which gives its picture to **Result**. Double-click **Moves** to open it.

Drag a sequence from the list on the left into the graph. It becomes a state that plays it:

![The sequence Walk is dragged into the graph, beside the state Idle](Images/AnimationBlueprints-Drag.png)

The state **Entry** says where it starts, so draw an arrow from it to the first state.

## Draw the arrows

Drag from the **edge** of a state to another state. Drag its middle to move it.

![An arrow is drawn from the edge of Idle to Walk](Images/AnimationBlueprints-Arrow.png)

The new arrow is chosen. On the right, press **+** beside **Rules** and say when it is taken:

![The arrow from Walk to Idle is chosen, and its rule on the right says that Speed is at most 5](Images/AnimationBlueprints-Rule.png)

When an arrow has several rules, all of them must be true. For anything else, choose **Any Of**, **All Of** or **Not** as the rule.

| Value of the arrow | What it does |
| --- | --- |
| **Rules** | When it is taken |
| **At the End** | It is taken when the animation is over, such as after an attack |
| **Priority** | When two arrows could be taken, the higher number wins |
| **Between** | A sequence that plays on the way, such as getting up |
| **May Restart** | From **Any State**, it can start the state again that plays already |

An arrow that says nothing is never taken. It gets red, and the reason stands on it:

![The arrow from Attack to Idle is red: it is never taken, so give it a rule or turn on At the End](Images/AnimationBlueprints-Problem.png)

### Start something from everywhere

An attack can start while the character stands and while it walks. You do not need an arrow from each state:

1. Click **Add Node** and select **Any State**.
2. Draw one arrow from it to **Attack**, with the rule *Attack*.
3. Draw an arrow from **Attack** back to **Idle**, and turn on **At the End**.

![Any State leads to Attack, and Attack leads back to Idle at the end](Images/AnimationBlueprints-AnyState.png)

### Share a rule

When several arrows ask the same, add a **Conduit** and lead them through it. An arrow passes it only when its rules are true, and when an arrow out of it can be taken too.

## Try it out

Set the values on the left, and the preview does what your character would do in the game. **Fire** fires a trigger.

<img src="Images/AnimationBlueprints-Preview.png" width="250" alt="The preview at a speed of 120: the character walks, and the arrows out say that Speed must be at most 5 and that Attack is false">

When it does not do what you want, look at **Arrows Out**. Each line says what the arrow waits for and what the value is now, such as *Speed ≤ 5 (120 now)*.

These values are only for the preview. They do not change the blueprint.

## Turn the character

1. In the bar, click **Animation Blueprint** to go back to the top.
2. Drag from the pin of **Moves** to an empty place, and select **Set Direction**.

   ![A line goes from Moves to an open menu, which finds Set Direction](Images/AnimationBlueprints-AddDirection.png)

3. Link **Set Direction** to **Result**.
4. Pick your direction in its field.

![Moves is linked to Set Direction, which is linked to Result, and its direction is Way](Images/AnimationBlueprints-Direction.png)

Drag the point under **Values** to turn the character. While the direction is zero, it looks where it did before, so it does not turn when it stops.

## Put something else into a state

Double-click a state to see what it shows. A state can hold more than one sequence:

| Node | What it does |
| --- | --- |
| **Play** | Plays an animation. **Speed Value** makes it faster with a value, such as steps that fit the speed |
| **Set Direction** | Turns the character while the state plays |
| **State Machine** | Has states of its own, such as *Stand* and *Aim* in *Attack* |

## Use it in a scene

Drag the blueprint from the **Content Browser** into the **Viewport**. The new entity has a **Sprite** and an **Animator** that plays the blueprint. For each other layer of the set, a sprite lies under it.

For a character that you have already, pick the blueprint in **Blueprint** of its **Animator**.

A value that follows no property gets what your code gives it:

```cpp
FAnimators::Fire(GetEntity(), "Attack");
```

[2D Animation](../Technical/Animation.md#let-a-blueprint-decide) shows the rest.

## Watch it in the game

1. Click **Play**.
2. Choose the character in the **Outliner**.
3. Open its blueprint.

The window now shows this character. Its state and the last arrow are lit, and **Arrows Out** says why it does not go on. You can fire its triggers from here.

![The game runs, and the window shows the state Walk of the entity Scout, with its values](Images/AnimationBlueprints-Live.png)

## Change a blueprint from a script

A blueprint is a graph, so all [commands for graphs](../Technical/CommandLine.md#commands-for-prefabs-and-assets) work on it. These are for a character while the game runs:

| Command | What it does |
| --- | --- |
| `animation.show` | Lists its state, its values and its arrows out |
| `animation.set` | Changes a value |
| `animation.go` | Goes to a state |

## If something is wrong

| You see | Do this |
| --- | --- |
| *Nothing plays yet* in the preview | The state machine has no states, or no arrow leads out of **Entry** |
| The character stays in a state | Look at **Arrows Out** to see what it waits for |
| It goes back and forth between two states | Both rules are true at the same time. Write *more than 5* for one and *at most 5* for the other |
| An attack comes too late | The trigger waited. Make its **Hold** shorter |
| An attack is lost | No arrow was there in time. Make **Hold** longer, or start it from **Any State** |
| `Play` in your code does nothing | The **Animator** has a blueprint, and that decides. Fire a trigger instead |

## Next

- [Animation Sets](AnimationSets.md): add animations, sounds and the boxes of hits
- [Graph Editor](GraphEditor.md): choose, copy, find and tidy
- [2D Animation](../Technical/Animation.md): give values from code, and add your own nodes
