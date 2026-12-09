# 5. Using the Editor

**Guide 5 of 12** · Previous: [4. Building and Running](04-BuildingAndRunning.md) · Next: [6. Your First Behavior](06-YourFirstBehavior.md)

You will place an entity, move and change it, play the scene, and save it.

You need: a project with a picture or a prefab in `Content/` (guide 3).

## 1. Open it

In the Launcher, select the project and press **Open in Editor**. It opens the project's startup scene.

![The editor, with a placed prefab selected](../Images/Guide-Editor.png)

| Part | Shows |
| --- | --- |
| **Viewport** | the scene: right-drag pans, the wheel zooms |
| **Outliner** | every entity of the scene, in folders and under their parents |
| **Details** | the selected entity's components and behaviors |
| **Content Browser** | the project's assets |
| Toolbar | **Play**, **Save**, **Build & Run** and the command search |

## 2. Place something

Drag a picture or a prefab from the Content Browser into the view. It follows the mouse in the world while you drag, and lands where you let go. The new entity is selected.

## 3. Move it

Pick a tool from the top left of the view, or press its key:

| Key | Tool |
| --- | --- |
| Q | Select |
| W | Move |
| E | Rotate |
| R | Scale |

Drag the gizmo's arrows or rings. The grid and angle buttons next to the tools set the snapping. Press **F** to bring the selection to the middle of the view. [Inside the viewport](../Reference/Editor.md#inside-the-viewport) explains how the view moves and why walls hide the grid and badges.

## 4. Change it

In **Details**, type a value or drag over a number. **Add** gives the entity more components or behaviors. A blue dot marks every value that differs from its default, and the reset arrow puts it back.

In the **Outliner**, click to select, press **F2** to rename, **Ctrl D** to duplicate and **Del** to delete.

## 5. Play

Press **Play** (**Alt P**). The game runs in the view, in its own copy of the scene.

- **Pause** stops the clock; the button next to it steps one frame.
- **F8** leaves the game's camera to look around, and goes back.
- **Stop** (**Esc**) ends it. The scene is exactly as it was before you pressed Play.

## 6. Undo and save

**Ctrl Z** undoes and **Ctrl Y** redoes; **Edit → Undo History…** lists every step. Unsaved entities have a blue dot in the Outliner, and the toolbar's **Save** shows how many there are. Press **Ctrl S** to save them.

Any action is one **Ctrl K** away: type its name.

## Next

[6. Your First Behavior](06-YourFirstBehavior.md) gives an entity its own code. [Editor](../Reference/Editor.md) covers every panel.
