# Editor

The editor is the program where you build the scenes and prefabs of your game, and play them. When your project has C++ code, it has its own editor, which contains that code. Thus you see your own components in it, and you can change their values.

## Start the editor

Double-click the `.project` file of your project. You can also select the project in the Launcher and click **Open in Editor**.

If the project has C++ code, the Launcher builds it first.

A small window with the moon shows at once. It names the step that the editor is at, and closes when the editor is ready.

## The window

![The editor: the row of open documents under the top bar, the Viewport in the middle, the Outliner above Details on the right, and the Content Browser, the Output Log and Problems below](../Images/Editor.png)

| Panel | What you do in it |
| --- | --- |
| **Viewport** | See the scene, and move its entities |
| **Outliner** | Find an entity by name. The eye hides it in the viewport, but not in the game. |
| **Details** | Change the components of the selected entity. If you select nothing, it shows the settings of the scene. |
| **Content Browser** | Find, import, rename and delete assets |
| **Output Log** | Read the messages of the engine and of your game |
| **Problems** | Find errors in the scene, and repair them |
| **History** | See each change of the tab in front, and undo it |
| **Scenes** | See all scenes of the project |
| **Audio Mixer** | Set the volume of the music, the effects and the interface, and see what plays |
| **Lights** | See each light of the scene in one table. Change its values there, or turn it off. |
| **Physics** | See each body, and what touches now. Use it while the game plays. |
| **Shared Properties** | Change one value in many assets at once. Refer to [Change several assets at once](Assets.md#change-several-assets-at-once). |
| **Reference Viewer** | See what an asset uses, and what uses it, before you delete it. Refer to [Reference Viewer](../Toolkit/ReferenceViewer.md). |
| **Localization** | Translate the texts of your game, and see how much is done. Refer to [Localization](Localization.md#translate). |
| **Tests** | Run the tests of your game, and see why one failed |
| **Debug Draw** | Draw colliders, light ranges and more over the scene. **Hide All** turns all of it off. |
| An asset's tab | Look at a mesh or a sound. Cut a texture into sprites. Change a flipbook, a material, the keys of an input file, the values of a data file or the widgets of a game screen. Double-click the asset in the **Content Browser**. |

The row under the top bar has a tab for each open document: the scene first, then its open prefabs and assets. `Ctrl Tab` shows the next tab. `Ctrl W`, the cross or a middle click closes one. **+** opens another scene. When there are more tabs than room, turn the wheel over the row.

While an asset is in front, the **Outliner** and **Details** step aside, and the asset fills their room. They come back with the scene's tab.

To give an asset its own window, drag its tab down out of the row, or right-click the tab and select **Undock**. The scene and its prefabs stay in the main window.

Drag the tab of a panel to move the panel. To keep your arrangement, use **Window > Layout > Save Layout As…**. To go back to the first one, use **Window > Layout > Reset to Default**.

A panel can also float over the window. Drag its tab out, or right-click the tab and select **Float Panel**. Each floating window and dialog has three buttons:

| Button | What it does |
| --- | --- |
| Minimize | Rolls it up to its title bar. The same button brings it back. |
| Maximize | Fills the room of the documents, under their row. The same button, or a double click on the title bar, brings it back. |
| Close | Closes it. In a dialog, this is **Cancel**. |

To open a closed panel, use the **Window** menu. It opens where it was last. Most panels float the first time; drag the title onto a dock to dock it. **Lights**, **Physics**, **Tests** and the other tools are in **Window > Debug**. In **Lights** and **Physics**, click a row to select its entity, or double-click it to see it in the viewport. To open **History**, select **Edit > Undo History**. To open **Scenes**, type `> panel.show Scene.Scenes` in the top bar.

## Find anything

Click **Search or run** in the top bar and type. One search finds assets, commands, settings, panels and entities. `Enter` opens the chosen row, or runs it. A game opens the same bar with `` ` ``, the key below Escape; the editor leaves that key to you.

| Type | To search |
| --- | --- |
| Only text | Everything |
| `>` | Commands |
| `/` | Assets |
| `@` | Entities of the open scene |

A command that needs a value waits for it: type the value and press `Enter`. With no text, `Up` brings back the last line. `Ctrl B` shows the chosen asset in the **Content Browser**. With no text, you see the open and the recent assets.

## Look around

The view menu, with the film camera at the right of the viewport toolbar, changes between the perspective view and **Look at 2D Plane**. Both show the same scene: the 2D view looks straight at it and never turns.

### In 3D

| To | Do this |
| --- | --- |
| Look around | Drag with the right mouse button |
| Fly | Hold the right mouse button and press `W`, `A`, `S`, `D`. `E` goes up and `Q` goes down. |
| Fly faster | Also hold `Shift` |
| Change how fast you fly | Turn the wheel while you fly |
| Orbit the point under the mouse | Hold `Alt` and drag with the left mouse button |
| Pan | Drag with the middle mouse button |
| Zoom | Turn the wheel |
| Look along an axis | Click a ball of the navigation disc in the corner |
| Go to the selected entity | Press `F` |

### In 2D

| To | Do this |
| --- | --- |
| Pan | Drag with the right or middle mouse button |
| Zoom | Turn the wheel |
| Go to the selected entity | Press `F` |

### See more views

- The layout button of the toolbar divides the viewport into two or four panes. Keys go to the pane that you clicked last.
- A bookmark keeps a view. Press `Ctrl Shift 1` to set one, and `Shift 1` to go back to it.
- The **Show** menu, with the eye, has the view modes and overlays that help you find problems of light and speed. Refer to [View Modes](Views.md).

## Change the mode

A mode gives the viewport tools for one kind of work. The menu at the top left of the viewport shows the mode that is on, and lists all of them. It is blue while a mode other than **Select** is on.

| Mode | Keys | What you do in it |
| --- | --- | --- |
| **Select** | `Alt 1` | Select entities and move them |
| **Terrain** | `Alt 2` | Shape and paint the ground, and put hills, roads, caves and water on it. See [Terrain](Terrain.md) |
| **Blockout** | `Alt 3` | Draw rooms, walls and stairs. See [Blockout](Blockout.md) |
| **Tiles** | `Alt 4` | Paint the tiles of a 2D level. See [Tiles](../Toolkit/Tiles.md) |

A mode opens its panel on the left. Close the panel, or go back to **Select**, to end the mode. A module can [add a mode](#add-a-mode) of its own.

## Edit a scene

### Open or make a scene

1. Press `Ctrl O` and select a scene, or press `Ctrl N` for an empty one.
2. Press `Ctrl S` to save. The editor asks for a name if the scene is new.

A prefab opens in its own tab, next to the scene. To learn about the two, refer to [Scenes and Prefabs](ScenesAndPrefabs.md).

### Add an entity

- For an asset, drag it from the **Content Browser** into the viewport.
- For a sprite, a camera or a light, right-click the viewport and use **Place Here**.
- For an empty entity, press `Ctrl Shift N`.

### Select entities

Click an entity in the viewport or in the **Outliner**. In the viewport, the icon of a light, a camera or a sky comes before everything behind it. Hold `Ctrl` to add or remove one. In the **Outliner**, hold `Shift` to select all entities between two clicks.

A prefab instance is one row in the **Outliner**, folded. Click its arrow to see its parts.

**Edit > Select** has the rest: all, none, the others, and the selection you had before. Right-click an entity and use **Select Same** to get every entity of its type or with its asset.

### Group entities

1. Select the entities.
2. Press `Ctrl G`. They go under a new entity, and move as one.

`Ctrl Shift G` takes them out again. Nothing moves in the scene.

### Hide and lock

| Keys | What they do |
| --- | --- |
| `H` | Hide the selected entities, or show them |
| `Shift H` | Show only the selected entities |
| `Alt H` | Show everything |

**Visibility > Lock** keeps a click in the viewport from picking an entity. The **Outliner** still selects it. The game never changes: it draws hidden entities.

### Move, rotate and scale

1. Select the entity.
2. Press `W` to move, `E` to rotate or `R` to scale.
3. Drag a handle. An arrow moves along one axis, a square along two.

If you select more than one entity, a move, a turn or a scale changes all of them.

To take back a drag, press `Esc` before you release the mouse button. This also works for a number that you drag in **Details**.

The toolbar also has these controls. Rest the mouse on one to see its name and what it is set to:

| Control | Use |
| --- | --- |
| The globe or the cube | Use the axes of the world or of the entity |
| The magnet | Turn the snap of the tool on or off. Moves, turns and scales each have a snap of their own, and the button switches the one of the tool in use |
| The arrow beside the magnet | Change the three snaps. The arrows go to the next usual size, or type one of your own |

Press `End` to put the selected entity on the floor below it.

### Change components

1. Select an entity.
2. In **Details**, click **Add Component**, type part of a name, such as `light`, and press `Enter`.
3. Change its values.

The fields for an asset and for an entity open the same kind of list. The arrow keys move in it, and `Esc` closes it.

Every asset field looks the same, in Details, Settings and the other panels. It shows a small picture of the asset, and its list shows each asset with a picture and its type. Rest the mouse on one to see it large. You can also drag an asset from the Content Browser onto the field.

Right-click a value to copy it, paste it, or set it back to its default.

A row such as **2 More** hides the values that you change less often. Click it to see them, and click **Less** to hide them again. A value that is not its default shows without a click.

A value made of several values has an arrow that folds it. Its values sit one step to the right. A list with elements has the arrow too.

The menu on a component's header does the same for all its values:

- **Reset** gives the defaults, or on a prefab instance the prefab's values.
- **Copy** and **Paste Values** take them to the same component of another entity.
- **Move Up** and **Move Down** change the order in which behaviors run.
- **Remove** takes the component off.

### Put a camera where you look

Use **Add Camera Here** to make a camera at your view. To move a camera that exists, right-click it and select **Look Through Camera**. The camera then follows your view until you click **Stop Looking Through Camera**.

### Copy and delete

Use `Ctrl X`, `Ctrl C`, `Ctrl V`, `Ctrl D` and `Del`. You cannot delete one entity out of a prefab instance. Open the prefab and delete it there.

## Play

1. Press `Alt P`. The game plays in the viewport.
2. Press `F8`, or click **Free the View** in the top bar, to move the view freely while the game runs. Do it again to go back to the game.
3. Press `Shift F1` to free the mouse from the game, so you can click the editor's buttons. Click the game to give it back.
4. Press `Esc` to stop.

While the game runs in the viewport, it gets the mouse buttons and the wheel over its picture, also when it never holds the mouse. The panels, menus and toolbars keep theirs. A click in the running game does not select. To select an entity with a click, press **Pause** or `Shift F1` first, then click the entity. After `Shift F1`, that click also gives the mouse back to the game.

The editor plays a copy of the scene. A game that quits, such as with `QuitGame` on `Escape`, stops Play too; the editor stays open. When you stop, all changes that the game made are gone.

### Keep a value that you changed while playing

1. While the game plays, change a value in **Details**. Or press `F8` and move an entity with the gizmo.
2. Press `Esc`. A notice shows what you changed.
3. Press **Keep**. The scene takes your values, as one undo step.

The notice goes after 12 seconds. **Keep Changes Made While Playing** in the menu next to **Play** does the same until you play again. It keeps only values. Entities and components that you add or remove while playing are gone.

While you play, **Pause** and **Step One Frame** in the top bar help you look at one moment.

The menu next to **Play** also has **Play from Here** and **Game Speed**.

### Play after a code change

- To see new code in the editor, press `Ctrl S` to save, then `Ctrl Alt R`. The editor builds, starts again, and opens the same scene.
- To build only the game and start it in its own window, press `Ctrl F5`.

## See what uses an asset

1. Right-click the asset in the Content Browser.
2. Select **Show References**.

![A material in the middle, the scene that uses it on the left, and its three textures on the right](Images/Editor-References.png)

The asset is in the middle. What uses it is on the left, and what it uses is on the right. Click a box to move to that asset. Refer to [Reference Viewer](../Toolkit/ReferenceViewer.md).

A red box is an asset that is gone. Select the asset that points at it, and pick another one there.

## Test your game

1. Open **Window > Debug > Tests**.
2. Select **Run All**. The panel builds the tests and then runs them.
3. Select a test that failed to see why.

![The Tests panel: a list of tests, and for the failed one the expected picture, the drawn picture and the difference](Images/Editor-Tests.png)

| To | Do this |
| --- | --- |
| Run a few tests | Tick them, then select **Run Picked** |
| Try again after a fix | Select **Run Failed** |
| Go to the code | Select the test, then **Open Code** |
| See what changed in a picture | Select a failed test of the group **Pictures** |

You can close the panel while the tests run. The status bar shows how far they are.

## Translate your game

Open **Window > Localization**. It finds the texts of your game, shows what is left in each language, and saves the translations. Refer to [Localization](Localization.md#translate).

## Zip your project

1. Open the menu to the right of **Build & Run Game** and select **Zip Project**.
2. Wait for the five steps: check, build, pack, try and zip.
3. Select **Show Zip** and send the zip.

A step that fails says why. **Show the Problem** opens the place to fix it.

| To change | Go to **Edit > Settings** |
| --- | --- |
| The name that players see, the icon, the version | **General** |
| The scenes that go in | **Scenes & Startup** |
| Whether the files are packed and encrypted | **General** |

A scene without a tick stays out, with what only it uses. The [Launcher](BuildSystem.md) shows the icon too. To split a game into parts, see [Packing a Game](../Toolkit/PackingAGame.md).

## Save and undo

`Ctrl S` saves all open scenes and prefabs. A blue dot marks each thing that is not saved.

If another program changes the files of an open scene or prefab, such as a version control program, the editor opens it again. If you have changes that are not saved, the editor keeps them, and asks at the next save:

| Button | Effect |
| --- | --- |
| **Overwrite with My Changes** | Saves the objects that you changed over the files, and takes all other changes from the disk |
| **Discard Mine and Reload** | Opens the files again. You lose your changes in these documents |
| **Cancel** | Saves nothing |

After **Overwrite with My Changes** or **Discard Mine and Reload**, the undo history of a document that opened again is empty.

`Ctrl Z` and `Ctrl Y` undo and redo in the tab in front. Each tab has its own history: the scene, a prefab, a material, a graph, an effect. The **Edit** menu and the **History** panel show the one of the tab in front.

| A change | Undo it in |
| --- | --- |
| Of an asset that is open in a tab | The tab of the asset |
| Of the graph of a material, or of another file in the table of a data asset, made in that tab | That tab |
| Of an asset that has no tab, such as one from **Shared Properties** or a command | The scene or the prefab |

When you close the tab of an asset, its history goes away. The file keeps the changes. If a later change of the same file is in the history of another tab, undo that one first. Until then, the editor says that the file changed, and changes nothing.

A deleted asset goes to the folder `Saved/Deleted` of the project. To get it back, click the Content Browser and press `Ctrl Z`. After a restart, move its `.asset` file back by hand. A scene or prefab also has its id folder there.

If the editor or the computer stops during a move, the next start takes the move back. No asset loses its id.

### Get your work back after a crash

The editor copies unsaved work to `Saved/Autosave.toml` of the project every 2 minutes, and before each Play. It never writes over your scenes.

1. Open the project again after a crash. The editor lists the unsaved work.
2. Press `Enter` to restore it, or select **Discard Unsaved Work**. To decide later, close the question: search **Restore Unsaved Work** in the top bar to see it again.
3. Save when you are happy with it. `Ctrl Z` takes the restored work away again.

To change how often, set **Autosave Interval** in Settings. With two editors on one project, only the first one copies.

### Type a name or a value

Every field in the editor works the same way:

| To | Do |
| --- | --- |
| Keep what you typed | Press `Enter` or `Tab`, or click somewhere else |
| Take it back | Press `Esc` |
| Take it back later | Press `Ctrl Z`. Each field is one step |

If a name or a value cannot be used, the field turns red and tells you why. Type another one, or press `Esc`. If you click somewhere else, the old value stays.

A setting has no undo step. Its reset button gives back the default.

## Keyboard shortcuts

To change a shortcut, open **Edit > Settings > Keyboard Shortcuts**, click its keys and press new ones.

| Keys | What they do |
| --- | --- |
| **Files** | |
| `Ctrl N`, `Ctrl O` | New scene, open scene |
| `Ctrl S` | Save all |
| `Ctrl Q` | Quit |
| **Edit** | |
| `Ctrl Z`, `Ctrl Y` | Undo, redo in the tab in front |
| `Ctrl H` | Every change, to go back to one |
| `Ctrl X`, `Ctrl C`, `Ctrl V` | Cut, copy, paste |
| `Ctrl D`, `Del` | Duplicate, delete |
| `F2` | Rename the selected entity |
| `Ctrl A`, `Ctrl Shift A`, `Ctrl I` | Select all, none, the others |
| `Ctrl Alt Z`, `Ctrl Alt Y` | The selection before, the selection after |
| `Ctrl G`, `Ctrl Shift G` | Group, ungroup |
| `Ctrl Shift N` | Create an entity |
| `Ctrl ,` | Settings |
| **Viewport** | |
| `Q`, `W`, `E`, `R` | Select, move, rotate, scale |
| `[`, `]` | Smaller or larger snap size of the tool in use |
| `F` | Show the selected entity |
| `End` | Put the selected entity on the floor |
| `5` | Perspective view |
| `7`, `Ctrl 7` | Top view, bottom view |
| `1`, `Ctrl 1` | Front view, back view |
| `3`, `Ctrl 3` | Right view, left view |
| `Alt 1` to `Alt 9` | Change the [mode](#change-the-mode) |
| `Ctrl Shift 1` to `Ctrl Shift 9` | Set a bookmark |
| `Shift 1` to `Shift 9` | Go to a bookmark |
| `F9` | Save a picture of the viewport |
| **Play and build** | |
| `Alt P` | Play |
| `Esc` | Take back the typing or the drag, or close the menu. With none of them, stop |
| `F8` | Change between the game and the free view |
| `Shift F1` | Free the mouse from the game; a click on the game takes it back |
| `Ctrl F5` | Build the game and run it |
| `Ctrl Shift B` | Build |
| `Ctrl Alt R` | Build the editor and start it again |
| **Assets** | |
| `Ctrl Space` | Show the Content Browser |
| `Ctrl B` | Show the asset of the selected entity |
| `Alt Shift R` | List the entities that point at the selected one |
| `Alt Left`, `Alt Right` | Go back or forward in the Content Browser |
| `Enter` | Open the asset |
| `Ctrl Z`, `Ctrl Y` | In the Content Browser: undo or redo a change of files |
| `Ctrl X` | In the Content Browser: cut, to move with `Ctrl V` |
| **Localization** | |
| `Ctrl Enter` | The next text that is left to translate |
| `Alt Up`, `Alt Down` | The text before, the text after |
| `Ctrl Z`, `Ctrl Y` | In the Localization window: undo or redo a change of a translation |

## Settings

**Edit > Settings** shows the settings of the project and of the editor. A setting of the game goes to the project file, which all persons on the project share. A setting of the editor goes to your own file. Refer to [Settings and Console](SettingsAndConsole.md).

## Add a command

A command is a new function of the editor. It has a name in the top bar's search, runs as a typed line, and can have a menu item and a shortcut.

Register it in the module class of your game. If you have that class already, add only the function `Register`:

```cpp
#include "Core/Commands/Registries/MCommandRegistry.h"
#include "Core/Commands/Types/FCommandArguments.h"
#include "Core/Modules/Objects/MModule.h"
#include "Core/Modules/Objects/MRegistries.h"

class MMyGameModule final : public MModule
{
public:
    void Register(MRegistries& Registries) override
    {
        FCommandDesc Hello("mygame.hello", "Say Hello");
        Hello.Category = "My Game";
        Hello.Description = "Shows a message.";
        Hello.Shortcut = "Ctrl Shift H";
        Hello.Menus = {"MainMenu.Entity"};
        Hello.Run = [](const FCommandArguments&) -> TResult<FCommandResult>
        {
            return FCommandResult("Hello.");
        };
        Registries.GetRegistry<MCommandRegistry>().Register(MoveTemp(Hello));
    }
};

IMPLEMENT_MODULE(MMyGameModule)
```

To know where this class goes, refer to [Modules](Modules.md).

A command can take values. Give it one input for each value, and read the value in `Run`. The user then types `mygame.greet --name=Ada`:

```cpp
FCommandDesc Greet("mygame.greet", "Greet a Person");
Greet.Inputs.Add(FCommandInput::MakeRequired("name", "text", "Who to greet"));
Greet.Run = [](const FCommandArguments& Arguments) -> TResult<FCommandResult>
{
    return FCommandResult(FString::Format("Hello, {}.", Arguments.GetArgument("name")));
};
```

For a value that the user can leave out, use `MakeOptional`, and read it with `GetArgumentOr("name", "you")`, or a number with `ReadNumber("size", 100.0f)`.

Set `bUndoable` for a command that changes the scene or an asset, so that one undo takes back all of it. If it changes an asset, write the name of the input with the asset in `ChangesInput`. The change then goes into the history of the tab of that asset. Panels do the same with `IEditorContext::GetAssetHistory`, and `GetHistory` gives the history of the tab in front. An asset editor that also changes other files says so in `Holds`.

In the editor, the command `mygame.hello` is in the **Entity** menu. `Menus` can hold these names:

| Name | Menu |
| --- | --- |
| `MainMenu.File`, `.Edit`, `.Entity`, `.Window`, `.Build`, `.Help` | A menu of the top bar |
| `Outliner.Context` | Right-click in the **Outliner** |
| `Viewport.Context` | Right-click in the viewport |
| `ContentBrowser.Context` | Right-click an asset |
| `ContentBrowser.Context.Texture` | Right-click an asset of one type. Put any type at the end |
| `SpriteEditor.Sheet` | The buttons above the pieces of a texture while no piece is chosen |
| `Graph.Node`, `Graph.Canvas` | Right-click a box, or an empty place, in any graph |
| `Graph.Link` | Right-click a line in the Graph Editor |
| `Graph.References.Node`, `Graph.References.Canvas` | The same, only in the Reference Viewer. For another graph, use its kind |
| `Details.Property` | Right-click a value in **Details** |

A menu fills in the inputs of your command that it knows. The menu of an entity gives `entity`, and the menu of an asset gives `asset`. The menu of a box gives `kind`, `node` and, for the box of an asset, `asset`. [Graphs](Graphs.md#add-to-the-menus) lists what the menus of the Graph Editor give. A command that needs another input does not show in that menu.

To add items to the menu of a panel's tab, give the panel a `TabMenu`.

## Add a panel

If the panel also helps while the game runs alone, make it in your game. Refer to [Tool Panels](ToolUI.md). The editor then shows it in **Window > Debug**.

If the panel needs the selection or the open scene, make it an editor tool in your editor module, such as `WeatherEditor`. That is an `EditorModule` with `"EditorFramework"` and `"UI"` in its `Dependencies`:

1. Make the files `Weather/SelectionPanel/Tools/MSelectionTool.h` and `.cpp` in the `Private` folder of the module `Weather`:

   ```cpp
   // MSelectionTool.h
   #pragma once

   #include "EditorFramework/Panels/Tools/MEditorTool.h"

   class MSelectionTool final : public MEditorTool
   {
   public:
       static constexpr FName ToolId = FName("Weather.Selection");

       explicit MSelectionTool(class IEditorContext& InEditor);

   private:
       void Draw();

       class IEditorContext& Editor;
   };
   ```

   ```cpp
   // MSelectionTool.cpp
   #include "Weather/SelectionPanel/Tools/MSelectionTool.h"

   #include "EditorFramework/EditorContext/Interfaces/IEditorContext.h"
   #include "UI/Libraries/LUILibrary.h"
   #include "UI/Types/FUIPanelGroups.h"

   MSelectionTool::MSelectionTool(IEditorContext& InEditor)
       : MEditorTool(InEditor), Editor(InEditor)
   {
       FUIPanelDesc Panel(ToolId, "Selection");
       Panel.Group = FUIPanelGroups::Scene;
       Panel.DefaultDock = EUIDock::RightBottom;
       Panel.Draw = [this]() { Draw(); };
       RegisterPanel(MoveTemp(Panel));
   }

   void MSelectionTool::Draw()
   {
       const FEntity Entity = Editor.GetSelection();
       LUILibrary::Text(Entity.IsValid() ? Entity.GetName() : "Nothing is selected.");
   }
   ```

2. Register the tool in the `Register` of the module class:

   ```cpp
   #include "EditorFramework/EditorRegistries/Registries/MEditorToolRegistry.h"
   #include "Weather/SelectionPanel/Tools/MSelectionTool.h"

   void Register(MRegistries& Registries) override
   {
       FEditorToolDesc Tool;
       Tool.Id = MSelectionTool::ToolId;
       Tool.Create = [](IEditorContext& Editor) -> TUniquePtr<MEditorTool> { return MakeUnique<MSelectionTool>(Editor); };
       Registries.GetRegistry<MEditorToolRegistry>().Register(MoveTemp(Tool));
   }
   ```

   The editor makes each registered tool when it starts, in this order, and destroys it when it stops. The panels and commands that the tool registered (`RegisterPanel`, `RegisterCommand`) go with it. Register a command that changes the scene with `RegisterEditCommand`: it runs only while the game is stopped.

3. Build the project and start its editor. The panel is in **Window > Debug**. To put it at the top of the **Window** menu, with **Outliner** and **Details**, set `Panel.bMainSection = true`.

To work on the scene with the mouse, such as with a brush, override these functions of `MEditorTool`:

| Function | Use |
| --- | --- |
| `HandleViewInput(Input)` | Gets the sight line under the mouse and the left button, each frame. Return true to keep the button from selecting and from moving the gizmo |
| `AddViewShapes(Out)` | Adds lines and shapes to the scene in the viewport, such as the ring of a brush |

`Input.FindHit` gives what the sight line meets first. `Input.GetPixels(Point)` tells how far a point is from the mouse on the screen, to grab a handle. When your tool brings a new kind of ground, register an `FGroundFinderDesc` in `MGroundFinderRegistry`: then new entities, splines and pieces lie on it.

To move something while the button is held, derive a class from `MViewDrag`. Its constructor takes what your tool needs. Start it in the frame of the press:

```cpp
bool MPathTool::HandleViewInput(const FToolViewInput& Input)
{
    const int32 Point = FindPoint(Input);
    if (Input.bPressed && Point != IndexNone)
    {
        Editor.BeginDrag("Move Path Point", MakeUnique<MPathDrag>(Editor, Path, Point));
    }
    return Point != IndexNone;
}
```

| Function | Use |
| --- | --- |
| `Move(Input)` | Follows the mouse, each frame. Before you change an entity, call `Modify` of `GetTransactions()` |
| `Finish()` | The button was let go. Return false to take everything back |
| `TakeBack()` | The drag was taken back. The editor restores the scene; put back here what is only in your tool |

The editor does the rest. The drag is one step to undo, `Esc` takes it back, and it ends when the game starts or another tool gets the mouse. While it runs, no other tool sees the mouse.

`Input.FindNearest(A, B)` and `Input.FindOnPlane(Point, Normal)` find the place on a line or on a plane that the mouse points at.

The Spline, Blockout and Terrain panels work this way. See `MSplineDrag` in `Engine/Source/Editor/SplineEditor` for a short one.

### Show a graph

A graph is boxes with lines between them, such as in the Reference Viewer. Your panel says which boxes and lines there are, and `WGraphWidget` draws them. It scrolls, zooms and finds a box, and each box has a menu:

```cpp
#include "Authoring/Graphs/Libraries/LGraphPicturesLibrary.h"
#include "EditorFramework/Graphs/Widgets/WGraphWidget.h"

// Members of the panel: FGraphPicture Picture; FGraphViewState ViewState;
FGraphNodeView Sword;
Sword.Id = "Sword";
Sword.Title = "Sword";
Sword.bMain = true;
FGraphNodeView Iron;
Iron.Id = "Iron";
Iron.Title = "Iron";
Iron.Detail = "3 of them";
Iron.Column = -1;
Picture.Nodes = {Sword, Iron};
Picture.Links = {FGraphLinkView(1, 0)};

// In Draw
const FVector2 Size = LUILibrary::GetAvailableSize();
LGraphPicturesLibrary::PlaceColumns(Picture, WGraphWidget::GetRoom(Size));
const int32 Clicked = WGraphWidget::Draw(FName("Recipes"), Editor, Picture, ViewState, Size);
```

A line goes from the box with the first index to the box with the second one. `Column` is 0 in the middle, less than 0 on the left and more than 0 on the right. `Row` counts from the top of the column. Give each box an `Id` that no other box has.

`FName("Recipes")` is the kind of the graph. Other modules add commands to its menus with `Graph.Recipes.Node` and `Graph.Recipes.Canvas`. To find boxes, draw the field `WGraphWidget::DrawFind` in the bar of your panel.

To let scripts and AI programs read your graph, register an `FGraphViewDesc` in `MGraphViewRegistry`. Its `Make` gives the boxes and lines about one thing, such as a recipe. Then `graph.view --kind=Recipes --about=Sword` lists them.

### Add a mode

A mode is an entry in the menu at the top left of the viewport. It opens a panel. Register it beside the tool that makes the panel:

```cpp
#include "EditorFramework/EditorRegistries/Registries/MEditorModeRegistry.h"

FEditorModeDesc Mode;
Mode.Id = FName("Weather");
Mode.Name = "Weather";
Mode.Description = "Paint where it rains";
Mode.Icon = "Weather.Rain";
Mode.Panel = MWeatherTool::ToolId;
Registries.GetRegistry<MEditorModeRegistry>().Register(MoveTemp(Mode));
```

A mode that works in the viewport has a class of its own. The tool with the panel keeps it, and gives it in `GetMode`:

```cpp
#include "EditorFramework/Panels/Modes/MEditorMode.h"

class MWeatherMode final : public MEditorMode
{
public: // Functions
    static constexpr FName ModeId = FName("Weather");

    explicit MWeatherMode(IEditorContext& InEditor) : MEditorMode(InEditor, ModeId) {}

    void Leave() override;

    bool HandleViewInput(const FToolViewInput& Input) override;
};

// In MWeatherTool
MEditorMode* GetMode() override { return &Mode; }
```

The editor calls `Enter` and `Leave` when the mode begins and ends. While it is on, the editor calls `Update`, `HandleViewInput` and `AddViewShapes` in each frame. Use the same id for the menu: `Mode.Id = MWeatherMode::ModeId;`.

`Icon` is the picture in the menu, here `Resources/Icons/Rain.png` in the module `Weather`. See [icons](ToolUI.md#icons). The mode has a command, here `mode.weather`, and the next free one of the keys `Alt 2` to `Alt 9`.

### Give a component an icon, a badge and lines

Tell the editor what an entity with your component is. The Outliner then has its type, its icon and its color, and the viewport marks it:

```cpp
#include "EditorFramework/EditorRegistries/Registries/MEntityKindRegistry.h"
#include "EditorFramework/Views/Libraries/LBadgesLibrary.h"
#include "Weather/Components/CStormComponent.h"
#include "World/Objects/MWorld.h"

void Register(MRegistries& Registries) override
{
    FEntityKindDesc Storm = FEntityKindDesc::Of<CStormComponent>("Storm", 100);
    Storm.PaintBadge = [](FImage& Image)
    {
        LBadgesLibrary::Paint(Image, FColor::White(), LBadgesLibrary::Circle(FVector2(), 5.0f));
    };
    Storm.AddLines = [](FEntity Entity, const FTransform& World, const FEntityLines& Out)
    {
        Out.AddLine(World.Location, World.Location + FVector::Up() * Entity.GetComponent<CStormComponent>().Height);
    };
    Storm.Placing = FEntityPlacing("Storm", "Weather", "Storm");
    Registries.GetRegistry<MEntityKindRegistry>().Register(MoveTemp(Storm));
}
```

| Field | Use |
| --- | --- |
| `Name`, `Icon`, `Color` | How lists show the entity. Kinds with the same name are one type in the filters of the Outliner |
| `Order` | An entity with several components is what the lowest number says. Lights have 10 to 13, a camera 20, a mesh 40 and a sprite 60 |
| `PaintBadge` | Paints the round badge in the viewport. Without it, the entity has a small dot |
| `bShows` | Set it when the entity is seen without a mark, such as a mesh |
| `AddLines` | Adds lines while the entity is selected, such as where a camera looks |
| `Placing` | Adds the entity to **Place Here** in the menu of the viewport: its label, its submenu, its name and its rotation |

The lights, the camera and the terrain are made this way. See `LBuiltInEntityKindsLibrary` in `Engine/Source/Programs/Editor`.

### Offer a list to pick from

A text that must be one of some names is easier to pick than to type. Mark it with `Options` and the name of a list:

```cpp
MPROPERTY(EditAnywhere, Options("EntityProperties"))
FString Watched;
```

The engine has these lists:

| List | What a person picks |
| --- | --- |
| `EntityProperties` | A property that entities have, such as `Transform.Local.Location.Z` |
| `SpritePieces` | A piece of the texture in the property `Texture` beside it |

Register your own list in `Register` of an editor module. The function runs when the field shows:

```cpp
#include "EditorFramework/EditorRegistries/Registries/MPropertyOptionsRegistry.h"

FPropertyOptionsDesc Elements;
Elements.Name = "Elements";
Elements.GetChoices = [](IEditorContext& Editor, const FPropertyRowView& Row) -> TOptional<TArray<FString>>
{
    return TArray<FString>{"Fire", "Ice", "Poison"};
};
Registries.GetRegistry<MPropertyOptionsRegistry>().Register(MoveTemp(Elements));
```

### Give a struct a field of its own

The editor shows a struct as one row for each of its properties. When one field says it better, such as a bar for a range of colors, draw it yourself. Register it in `Register` of an editor module:

```cpp
#include "EditorFramework/EditorRegistries/Registries/MPropertyFieldRegistry.h"
#include "UI/Libraries/LUILibrary.h"

Registries.GetRegistry<MPropertyFieldRegistry>().RegisterField<FPrice>(
    [](FStringView Id, FPrice& Price, const FPropertyRowView&, const FPropertyGridContext&, float Width)
    {
        LUILibrary::SetNextWidth(Width);
        return LUILibrary::DragInt(Id, Price.Coins, 0);
    });
```

`Price` is a copy. Change it and return true, and the editor writes it back for undo. Every panel that shows the struct uses your field.

### Change the scene from a panel

A panel must change the scene only through commands, or the user cannot undo the change:

```cpp
#include "Core/Commands/Types/FCommandArguments.h"

Editor.RunCommand("entity.create", FCommandArguments().SetArgument("name", "Rock"));
```

## Source

| Type | Responsibility |
| --- | --- |
| `MEditor` | Holds the open documents, the selection and the tools |
| `MEditorTool` | The base of each tool: it registers its panels and commands, removes them when it goes, and can update each frame and draw bars and dialogs over the panels (`DrawOverlay`). Some tools have no panel, such as the menu bar, the status bar, the command bar, the builds and the copies of unsaved work |
| `MEditorToolRegistry` | The registry of the tools, which editor modules fill in `Register` |
| `MEntityKindRegistry` | The registry of what the lists and the viewport show for an entity with a component |
| `IEditorContext` | What a panel can ask of the editor: commands, undo, the selection, the documents |
| `MMainWindowTool` | Makes the menus of the top bar |
| `MCommandRegistry` | Holds all commands |

The editor is in `Engine/Source/Programs/Editor`. `MEditorTool`, `MEditorToolRegistry`, `MEntityKindRegistry`, `IEditorContext`, the menus and the property grid are in the module `EditorFramework`, in `Engine/Source/Editor/EditorFramework`.
