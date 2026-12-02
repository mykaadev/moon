# 12. Using the Editor

**Guide 12 of 18** · Previous: [11. Building on the World](11-BuildingOnTheWorld.md) · Next: [13. Reflecting Components](13-ReflectingComponents.md) · [All guides](../README.md#guides)

Every project has an editor next to its game. In this guide you open Moon Miner's editor, add entities and move them, place a sprite from the project's assets, then play the game inside the editor, pause it, step it frame by frame and look at its live entities.

You need: a project built at least once, such as Moon Miner ([guide 1](01-GettingStarted.md)), and the world's entities and components from [guide 11](11-BuildingOnTheWorld.md).

## Step 1: Open the editor

In the Launcher, select **MoonMiner** and press **Open in Editor**. The Launcher builds the project, then starts `MoonMinerEditor`. From a terminal, the same is:

```sh
Engine/Build.sh --project Projects/MoonMiner
Projects/MoonMiner/Binaries/Development/MoonMinerEditor
```

The window has the viewport in the middle, the Outliner and Details on the right, and below, in tabs, the Content Browser, the Output Log and the other panels. The Play controls sit in the middle of the menu bar. [Editor](../Reference/Editor.md#the-window) names every part.

## Step 2: Add an entity

The editor opens the project's startup scene, which for Moon Miner is Moon: its view, its camera and its World Settings. Press **+** in the Outliner, or **Entity → Create Entity** (Ctrl Shift N). "Entity" appears in the Outliner and as a small circle in the middle of the viewport; it is selected, so the circle is larger and blue.

In Details, rename it, then drag over the **Location** numbers under Transform: the circle moves as you drag. Drag the viewport with the right mouse button to pan, and turn the wheel to zoom toward the mouse. Click on empty space to select nothing, and on the circle to select it again.

Press **Ctrl D** to duplicate it, then hold **Ctrl** and click the first entity in the Outliner: both are selected, and Details shows "2 entities". Drag **Location** there and both move, as one step that **Ctrl Z** undoes. Where their values differ, Details shows **Multiple Values**; click it to set one value for both.

## Step 3: Place a sprite

In the Content Browser, double-click **Ship.png**. A new entity named "Ship" appears in the middle of the view with a sprite of the ship. Details shows its components, Transform and Sprite, with their values. Change the **Rotation**'s third number, the yaw, and the ship turns; change its **Scale** and it grows; pick another picture in the sprite's **Texture** menu.

## Step 4: Play

Press **Play**. The viewport shows Moon Miner as it runs alone, in an amber frame, and the Outliner now lists the play world: a copy of the scene, with the ship, the rocks and the debris that the game's `OnStart` added. Your edit world waits unchanged.

Click in the viewport, then press **Enter** and fly with the arrow keys: while the viewport has focus, keys go to the game.

## Step 5: Pause, step and look

Press **Pause**. The game stops; select the ship in the Outliner, and Details shows its components, Moon Miner's own Ship component included, with its controls, and Body 2D, with its velocity. Press **Step** (the button next to Resume) a few times: each press runs one fixed step, so the ship moves a sixtieth of a second at a time. Move a rock in Details; it jumps there at once, and the physics takes its body along. Press **Resume** to let the game run again; the rock goes on from where you put it.

The console works here as in a game: press **`** and type `play.pause`, `play.step`, `play.stop` or `play.start`; **Esc** stops the game too. Press **F8** while it plays to leave the game's camera and look around freely, and F8 again to take the controls back; the arrow beside Play has Simulate, Play from Here and the time scale ([Play options](../Reference/Editor.md#play-options)).

## Step 6: Stop

Press **Stop**. The play world is thrown away with every change you made to it, and your edit world shows again, with your entity and your ship. Nothing is saved until you save the scene, which [guide 15](15-MakingAScene.md) does; the edit world is what you save and what Play starts from.

## Next

[13. Reflecting Components](13-ReflectingComponents.md): make your own components show and edit in Details. [Editor](../Reference/Editor.md) describes every part of the editor.
