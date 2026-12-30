# Flows

A **flow** is a list of things that happen one after the other while the game plays: a door that opens when somebody comes near, a talk, a quest, a cutscene. You put the steps in a graph and link them. No code is necessary.

![A character in front of a wall with a gate and two doors. The left door is open. At the bottom, the keeper of the gate says a line, with two answers below it](Images/Flows-Scene.png)

The picture shows the scene `Flows/Gate` of the project Sandbox. Open it and press **Play**. `WASD` walks, the arrow keys choose an answer, and `E` gives it.

## Make a door that opens

1. In the **Content Browser**, select **New**, then **Flow**. Double-click it.
2. Drag from the yellow arrow of **Start** to an empty place, and choose **Wait Until**.
3. Add a **Near** condition to it. Write the name of the player's entity in **Entity**.
4. Drag from **Wait Until** to an empty place, and choose **Move**.
5. In **Entity**, write `Wing`. In **Way**, set how far the door goes, such as 215 cm up.

![The flow of a door: it waits for the hero, moves the wing and turns on a lamp at the same time, and waits until the hero is gone](Images/Flows-Door.png)

Now put it in the scene:

1. Make the part of the door that moves a child of the door, with the name `Wing`.
2. Select **World Settings** in the Outliner. Under **Flows**, click **+** beside **Start With the Scene**.
3. Set the **Flow**, and set the door as its **Entity**.
4. Press **Play**.

![The flows of a scene in its World Settings, each with the entity that it is about](Images/Flows-Details.png)

All of these flows run side by side. Add the same flow again for each of your doors.

The [Graph Editor](GraphEditor.md) shows everything that you can do with nodes and links.

## Say which entity a step means

A step holds a name, such as `Wing`. The name means:

1. The child with this name of the entity that the flow is about.
2. Or else any entity with this name.

Leave the name empty for the entity that the flow is about. So one flow works for all of your doors, each with its own `Wing`.

## The steps

| Step | What it does |
| --- | --- |
| **Delay** | Waits for some seconds |
| **Wait Until** | Waits until all of its conditions hold |
| **Wait for Signal** | Waits until another flow or the game sends a signal |
| **Branch** | Goes on at **Yes** when all of its conditions hold, or else at **No** |
| **Compare** | Compares two values, and goes on at **Yes** or at **No** |
| **Random** | Goes one of its ways, by chance |
| **Repeat** | Goes round a number of times |
| **Side by Side** | Starts several lines at once |
| **Wait for All** | Goes on once all of the lines that lead to it have come |
| **Run Flow** | Runs another flow, and goes on when it is over |
| **Move** | Moves an entity to another one, or a way from where it is |
| **Turn On or Off** | Shows an entity and lets it run, or hides and stops it |
| **Set Property** | Changes a property of an entity, such as the intensity of a light, at once or over time |
| **Get Property** | Gives a property of an entity to other steps |
| **Set Value**, **Get Value** | Change and give a value of the flow. You add values when no node is selected |
| **Send Signal** | Tells other flows and the game that something happened |
| **Play Sound** | Plays a sound |
| **Play Effect** | Plays an [effect](Effects.md) at an entity |
| **Spawn Prefab** | Puts a prefab into the world |
| **Log** | Writes a line on the Output Log, to see that the flow came here |
| **End** | Ends the whole flow, also its other lines |

Your project can add its own steps, and [actions](../Technical/Actions.md#add-your-own-action), which are steps that take no time. The **Say** step of the Sandbox is one of them: it shows a line and waits for an answer.

## Try it

Press **Play** and open the flow. The steps where it is now light up. The **Now** panel on the left shows what each step waits for, and the values.

![A talk while the game plays: the step where it is has a bright border, and the panel on the left shows its answers as buttons](Images/Flows-Now.png)

| To do this | Do this |
| --- | --- |
| Give an answer | Click it in the **Now** panel |
| Go to the next step that needs a player | Click the button **Skip** |
| End the flow | Click the button **Stop** |
| Send a signal | Write its name in **Send a Signal**, and press `Enter` |
| See another entity with the same flow | Click it under **Runs** |

### See all flows at once

Open the console and type `flows`. Every flow that runs shows over the game: its name, the steps that it left, and the step where it is now, with what it waits for. Type `flows` again to hide them.

![The game with a list of its flows at the top left: the doors wait for the hero, and the talk waits for an answer](Images/Flows-All.png)

### Play from any step

Right-click a step and choose **Play From Here**. The game starts, and the flow is at this step at once. The steps on the shortest way to it leave the world as they would when they are over: a door is open, a lamp is on, a value has changed. When the game plays already, the flow goes there from where it is. When it is over, it starts again.

![The menu of a step, with Play From Here](Images/Flows-PlayFrom.png)

## Keep the progress in a save

Give the flow a **Save Name** in the World Settings: click **1 More** below the flow to see it. [Flows in code](../Technical/Flows.md#save-where-flows-are) shows how your game puts it in a save file.

## Make a type of your own

A dialogue or a quest can be a type of asset of its own, with its own properties and its own steps. In the Sandbox, `Flows/KeeperTalk` is a **Talk**: a flow with a speaker and a screen. [Flows in code](../Technical/Flows.md#make-your-own-type-of-flow) shows how to make one.
