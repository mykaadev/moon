# Graph Editor

The Graph Editor changes assets that are made of nodes with links between them: a skill tree, a conversation, the steps of a quest. Your project says which nodes there are, and the editor is the same for all of them.

![The Graph Editor with a skill tree: the bar at the top, five skills with links between them in the middle, and the values of the chosen skill on the right](Images/Graph-Window.png)

| Part | What it is for |
| --- | --- |
| **Bar**, at the top | Add a node, tidy the graph, see all of it, and find a node |
| **Graph**, in the middle | Move the nodes and link them |
| **Values**, on the right | Change the chosen node, or the whole graph when nothing is chosen |

Some graphs have a panel of their own on the left, such as the preview of a character. The arrow in the bar hides it and shows it again.

Each change is saved at once. `Ctrl Z` takes it back.

## Open it

Double-click a graph in the **Content Browser**, such as `Skills/HeroSkills` in the Sandbox project.

To make a new graph, right-click an empty place in the **Content Browser** and select its type, such as **Skill Tree**. If your project has no type of graph yet, refer to [Graphs](../Technical/Graphs.md).

## Read a node

![One node: its icon and title at the top, a pin on each side, a line about its values between them, and a note below the box](Images/Graph-Node.png)

| Part | What it shows |
| --- | --- |
| **Title** | What the node is. Its color shows the type of the node |
| **Pins**, the small circles | Where links end, on the left, and where they start, on the right. A pin without a link is hollow. Hold the mouse over it to read its name and what passes through it |
| **Line of text** | The most important values |
| **Text below the box** | A note that a person wrote |

### Nodes that run

In some graphs, the game goes from node to node, such as in the [flow](Flows.md) `Flows/DoorOpens`:

![Five nodes of a graph that runs: Start, Delay and Compare in a row, and two nodes named Move behind the pins Yes and No](Images/Graph-Runs.png)

| Pin | What it does |
| --- | --- |
| **Yellow arrow on the left** | Execute: a link that ends here runs the node |
| **Yellow arrow on the right** | Exit: runs the next node when this one is done. A node can have more than one, such as **Yes** and **No** |
| **Circle on the left** | An input: a value that the node takes |
| **Circle on the right** | An output: a value that the node gives |

Each type of value has its own color. Only pins of the same type can be linked, unless the type of graph says that others fit too: in a material graph, a number fits a color.

### States with arrows

In an [animation graph](AnimationGraphs.md), the nodes are states and have no pins. Drag from the **edge** of a state to another one to draw an arrow, and drag its middle to move it. The text on an arrow says when it is taken. Click the arrow to change that on the right.

Double-click a node that has something in it, such as a state, to go inside. The bar then shows the way back.

## Add a node

1. Right-click an empty place in the graph.
2. Type a part of the name.
3. Press `Enter`, or click the node that you want.

![The menu at the mouse, with a search field, the types of nodes, and Comment and Paste](Images/Graph-Add.png)

A double click on an empty place, `Tab` and the **Add Node** button open the same menu.

## Link two nodes

Drag from a pin of one node to a pin of the other. You can also let go anywhere on the box of the other node.

When two pins do not fit together, the line turns red, and the reason is at the mouse:

![A red line between two pins, with the reason beside the mouse](Images/Graph-NoLink.png)

### Add the next node with its link

Let go over an empty place instead. The menu then shows only the nodes that fit, and the new node is linked already:

![A line that ends at an open menu, which lists the nodes that fit](Images/Graph-DropLink.png)

### Remove a link

Click the line and press `Del`.

## Change the values

An input without a link has a field on the node. Change the value there:

![The node Delay with its field Seconds, in which a person types](Images/Graph-Field.png)

When you link the pin, the value comes from the link, and the field goes away. It comes back with its old value when you remove the link.

Some fields open a list. In the node **Compare**, pick the property of the entity in **Value**, how to compare it in **Is**, and write what to compare it with in **With**:

![The node Compare with a list open under Value: a search field with the text location, and three properties to pick from](Images/Graph-Pick.png)

### See the values that matter less

A node shows only what matters most, so that a graph stays easy to read. Some have more: hold the mouse over the node, and an arrow shows in its title. Click the arrow, or double-click the node, to see the rest. Do it again to make the node small.

![The node Move while it is open: below Way and Seconds, it also has its other values](Images/Graph-Open.png)

A value that you changed always shows.

To see all values in one place, click the node. Its values are on the right. Write a **Note** there too, and it shows below the box.

Click an empty place to see the values of the whole graph, such as **Start Points** of a skill tree.

## Choose and move

| To do this | Do this |
| --- | --- |
| Choose one | Click it |
| Choose more, or take one out | Hold `Ctrl` or `Shift` and click it |
| Choose an area | Drag over it from an empty place |
| Choose all | `Ctrl A` |
| Choose nothing | `Esc` |
| Move what is chosen | Drag one of the boxes |
| Copy, cut, paste | `Ctrl C`, `Ctrl X`, `Ctrl V`. A paste goes to the mouse, also in another graph of the same type |
| Make a copy beside it | `Ctrl D` |
| Delete it | `Del` |

A right click on a node lists the same things.

## Move around

| To do this | Do this |
| --- | --- |
| Zoom | Turn the wheel. What is under the mouse stays there |
| Move the view | Drag with the right or the middle mouse button |
| See all of it | `F` |
| Find a node | `Ctrl F`, then type a part of its title or its note. `Enter` goes to the next one |

## Keep it easy to read

**Tidy** puts the nodes in columns, each one to the right of those that link to it:

| Before | After |
| --- | --- |
| ![Five nodes that lie all over the place, with lines that cross](Images/Graph-Untidy.png) | ![The same nodes in three columns](Images/Graph-Tidy.png) |

### Lead a line around something

1. Double-click the line. It gets a point there.
2. Drag the point.

![A line that goes around a node through a point](Images/Graph-Bend.png)

To take the points away, right-click the line and select **Straighten**.

### Put a comment around nodes

1. Choose the nodes.
2. Press `C`.
3. Write the **Text** and pick a **Hue** on the right.

![A colored comment with a title around two nodes](Images/Graph-Comment.png)

Drag the title of the comment to move it with everything in it. To change its size, choose it and drag its lower right corner.

### Put nodes into a group

A group shows many nodes as one box.

1. Choose the nodes.
2. Press `Ctrl G`.
3. Write its name in **Text**, on the right.

![A group as one box, with a pin for each link that goes in or out, named after its node](Images/Graph-Group.png)

Double-click the group to see what is in it. The bar then shows the way back:

![The inside of the group, with the names of the graph and the group in the bar](Images/Graph-Inside.png)

`Ctrl Shift G` takes the group away and keeps its nodes. A group changes nothing in the game.

## Repair problems

The editor checks the graph after each change. A node with something wrong gets a red outline, and the reason stands below it:

![The node Ground Slam with a red outline and the reason below it](Images/Graph-Problem.png)

The bar shows how many problems there are, such as **1 Problem**. Click it to go to the next one.

## Change a graph from a script

Everything that you do here is a command too, for scripts and for AI programs:

```text
> graph.add HeroSkills --type=SandboxActiveSkill --from=dash
```

[Command Line](../Technical/CommandLine.md#commands-for-prefabs-and-assets) lists them.

## If something is wrong

| You see | Do this |
| --- | --- |
| A node that says that no module has its type | The code of this type is gone or has a new name. Bring it back, and the node works again. Its values are still in the file |
| A new link takes the place of an old one | The pin takes only one link. The code of the node sets this |
| You cannot change anything | The asset belongs to the engine or to a module. Copy it into your project first |

## Next

- [Animation Graphs](AnimationGraphs.md): decide with a graph what a character plays
- [Graphs](../Technical/Graphs.md): make a type of graph with your own nodes
- [Editor](../Technical/Editor.md#add-a-command): add entries to the menus of a graph
