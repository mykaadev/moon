# Scenes

A scene is a world saved to disk: the entities a person placed, with their components. The editor opens one scene at a time in its edit world, the game starts in the project's startup scene, and Play gives the game a copy of the scene being edited. [Guide 15](../Guides/15-MakingAScene.md) makes a scene and plays it; the [design notes](../Design/Scenes.md) explain the choices.

## How a scene is kept

A scene is not one big file. Each entity a person placed is its own small text file, named by the entity's lasting [id](#entity-ids-and-references), and the scene is the folder that holds them. Each file lists the entity's components and [behaviours](World.md#behaviours-and-tick-groups) as tables, with only the values that differ from their defaults:

```
Arena/Objects/
  ea3b…11.toml   the moon:   Transform (Location), Sprite (Tint)
  5c1e…f0.toml   the planet: Transform (Location), Sprite (Texture, Size), Spinner (Speed)
```

Three things follow from this:

- **Saving writes only what changed.** The writer always gives the same text for the same entity, so the editor compares each entity's text with its file and rewrites only the files that differ, and removes the files of deleted entities.
- **Play loads what a saved scene would.** Play writes every entity of the edit world as text and reads the texts into a fresh play world, then runs the game's `OnStart`. The game changes that copy freely; stopping throws it away.
- **Ids, not handles, cross the files.** An entity points at another through its id, which survives saving, loading, undo and Play. A handle lasts only as long as its world.

| Gives | Because |
| --- | --- |
| **No conflicts between people** | two people who change two different entities change two different files |
| **Readable diffs** | a change shows in version control as a few lines in one entity's file |
| **Exact change tracking** | comparing texts is the whole test, so no flag can drift from what is really on disk |
| **A faithful Play** | Play goes through the same text as a saved scene, so what plays is what would load |

| Costs | So |
| --- | --- |
| **Many small files** | a scene of ten thousand entities is ten thousand files; opening it reads each one |
| **Play copies through text** | starting Play writes and reads every entity, which takes longer as scenes grow |
| **Ids in file names** | the files say which entity they hold only inside; the editor's Outliner is the place to find an entity by name |

**How to use it:** place in a scene what exists when the scene begins: the level, its props, its spawn points, its settings. Things that gameplay makes while it runs, such as bullets or debris, are made in code; they have no id and are never saved. When a component needs another entity, give it an `FEntityRef`, never an `MEntity`.

## Files

A scene is a folder in the project's `Content` folder, named by its path there, such as `Scenes/Arena`:

```text
Content/Scenes/Arena/
├─ Arena.scene                                      the scene file: the asset that names the scene
├─ Arena.scene.meta                                 its asset id
└─ Objects/
   ├─ ea3b9f24-4ea5-42b4-83fe-a34c820cba11.toml     one file per entity, named by the entity's id
   └─ 5c1e02aa-9a1f-4c55-8f7e-0d2b6b1aa9f0.toml
```

The scene file holds the format, `[Scene]` with `Format = 1`. Each object file holds an entity:

```toml
[Object]
Id = "ea3b9f24-4ea5-42b4-83fe-a34c820cba11"
Name = "Moon"
Format = 1
Parent = "5c1e02aa-9a1f-4c55-8f7e-0d2b6b1aa9f0"

[Components.Transform]
Local.Location = [0.0, 200.0, 0.0]

[Components.Sprite]
Tint = "#7FD1B9FF"
```

| Part | Holds |
| --- | --- |
| `[Object]` | the entity's lasting id, its name, the format, its parent's id when it has one, its Outliner folder when it is in one, `Active = false` when it is switched off, and `Prefab` for a [prefab instance](Prefabs.md#instances)'s root, whose tables then hold only what differs from the prefab |
| `[Components.Name]` | a registered component, named by its type without `F` and `Component` (`FSpriteComponent` is `Sprite`), with its values that differ from the defaults as [property text](Reflection.md#saving-as-text). A table with no values still says that the entity has the component. A registered [behaviour](World.md#behaviours-and-tick-groups) has a table too, named without its `M` (`MShipController` is `ShipController`); behaviours come after the components, in the entity's order, and load in that order |
| `[Overrides.<path>]` | only in an instance's object: what the instance changed on one of its other entities, which the prefab makes. [Prefabs](Prefabs.md#how-an-instance-is-saved) describes it |

Writing the same entity always gives the same text, so saving a scene that did not change rewrites nothing, and a version control diff shows only what changed. Loading a scene then saving it gives the same files, byte for byte. A component in a file that no registered type is named for is skipped with a warning; an object written in a newer format, or with an id the world already has, stops the load with an error.

## World Settings

Each scene holds one object named "World Settings" with an `FSceneSettingsComponent`: the scene's 2D plane (`TopDown` on XY, or `Side` on YZ), the background color where nothing is drawn, the [2D physics](Physics2D.md#units-and-the-plane)' gravity, how sprites of the same draw order are sorted (`SpriteSort`: by texture, or lower on the screen on top, [Drawing](World.md#drawing-sprites-and-cameras)), and notes for people. The editor makes it for a scene that has none, edits it in the **World Settings** panel, and leaves it out of the Outliner. The game clears to the background when the scene loads; the editor's view of the scene uses it too, and looks at the scene's plane when the scene opens. `FScene::FindSettings(World)` finds it.

## Entity ids and references

Every entity in a scene has a lasting **id**, an `FEntityId` (a GUID). It keeps it through saving, loading, undo and Play; its handle, `MEntity`, lasts only as long as the world it is in. Entities that gameplay makes at run time have no id and are never saved.

| Call | Does |
| --- | --- |
| `Entity.GetId()`, `Entity.SetId(Id)` | the entity's id; the editor gives each entity it makes a new one |
| `World.FindById(Id)` | the entity with that id, or an invalid handle |
| `World.GetAuthoredEntities()` | every entity with an id |
| `FEntityId::New()`, `FEntityId::Parse(Text)`, `Id.ToString()` | make and read ids |

A component that points at another entity holds an `FEntityRef`, never an `MEntity`: the reference survives saving and Play, and files write the id. It is a [reflected property](Reflection.md#what-a-property-may-hold); Details shows the entity's name, with a menu of the world's entities.

```cpp
struct FTurretComponent final
{
    MPROPERTY(EditAnywhere)
    FEntityRef Target;
};

if (const MEntity Target = Turret.Target.Resolve(World); Target.IsValid()) { ... }
Turret.Target = FEntityRef::To(Ship);
```

## Loading and saving in code

| Call | Does |
| --- | --- |
| `Application.LoadScene(SceneAsset)` | adds the entities of a scene asset to the game's world; returns how many |
| `FScene::Load(World, Types, SceneFile)` | the same, from a scene file's path |
| `FScene::WriteObject(Entity, Types)` | an entity's object file text |
| `FScene::ReadObjects(World, Types, Texts)` | makes the entities of object texts, then gives them their parents |
| `FScene::ReadObjectFiles(SceneFile)` | the texts of a scene's object files |
| `FScene::GetObjectsDirectory(SceneFile)`, `GetObjectFile(SceneFile, Id)`, `IsObjectFile(Path)` | where the files are |

`Types` is the application's [component registry](Reflection.md#components-and-behaviours-in-tools): only registered components and behaviours are written and read. A game registers its own in a static `RegisterComponents`, so they are known before its startup scene loads:

```cpp
class MMoonMinerGame final : public MGame
{
public:
    static void RegisterComponents(MComponentRegistry& Types)
    {
        Types.Register<FShipComponent>();
        Types.Register<MShipController>();
    }
};
```

## The startup scene

The project file names the scene the game starts in, by its asset id:

```toml
[Project]
StartupScene = "8437ba77-c160-4d0c-8ef2-f05b77a9d783"
```

The game program registers the game's components, then the application loads the startup scene into its world before the game's `OnStart`, so `OnStart` finds the scene's entities. The editor opens the startup scene in its edit world instead; **File → Set as Startup Scene** writes the open scene into the project file.

## In the editor

| Part | Does |
| --- | --- |
| **File** menu | New Scene, Open Scene (the project's scenes, and Open Scene… with Ctrl O), Save All (Ctrl S), Save Scene as…, Set as Startup Scene |
| **Save N** in the menu bar | how many objects differ from their files; it saves them |
| the Outliner | the scene's name before the number of entities |
| the Content Browser | a scene's tile; a double click opens it |
| "Save changes before closing?" | before New Scene, another scene or quitting would lose unsaved objects: **Save All**, **Don't Save** or **Cancel**, with the names of the unsaved objects |
| **Play** | copies the edit world into the play world, as the scene would load, then runs the game's `OnStart` |

Opening or starting a scene clears the edit world and the undo history. `-Scene=Scenes/Arena` opens a scene other than the startup scene when the editor starts.

## Commands

| Id | Title | Inputs | Does |
| --- | --- | --- | --- |
| `scene.new` | New Scene | `discard` | starts an empty scene without a file |
| `scene.open` | Open Scene | `scene` (required), `discard` | opens a scene, such as `--scene=Scenes/Arena` |
| `scene.saveAs` | Save Scene as | `name` (required) | gives the scene the folder `Scenes/<name>`, makes it an asset, and writes every object; not for a prefab |
| `file.saveAll` | Save All | | writes the objects that changed, and removes the files of deleted ones, in every open document: the scene and any [prefab being edited](Prefabs.md#editing-a-prefab-on-its-own) |
| `scene.setStartup` | Set as Startup Scene | | writes the open scene into the project file |

`scene.new` and `scene.open` fail while the scene has unsaved objects, unless `--discard` is given; the editor's menus ask first instead. See [Commands and Undo](Commands.md) for how commands run.
