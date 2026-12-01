# Levels

A level is a world saved to disk: the entities a person placed, with their components. The editor opens one level at a time in its edit world, the game starts in the project's startup level, and Play gives the game a copy of the level being edited. [Guide 15](../Guides/15-MakingALevel.md) makes a level and plays it; the [design notes](../Design/Levels.md) explain the choices.

## Files

A level is a folder in the project's `Content` folder, named by its path there, such as `Levels/Arena`:

```text
Content/Levels/Arena/
├─ Arena.level                                      the level file: the asset that names the level
├─ Arena.level.meta                                 its asset id
└─ Objects/
   ├─ ea3b9f24-4ea5-42b4-83fe-a34c820cba11.toml     one file per entity, named by the entity's id
   └─ 5c1e02aa-9a1f-4c55-8f7e-0d2b6b1aa9f0.toml
```

The level file holds the format, `[Level]` with `Format = 1`. Each object file holds an entity:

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
| `[Object]` | the entity's lasting id, its name, the format, its parent's id when it has one, its Outliner folder when it is in one, `Active = false` when it is switched off, and `Prefab` and `Source` for an entity of a [prefab](Prefabs.md#instances) instance, whose tables then hold only what differs from the prefab |
| `[Components.Name]` | a registered component, named by its type without `F` and `Component` (`FSpriteComponent` is `Sprite`), with its values that differ from the defaults as [property text](Reflection.md#saving-as-text). A table with no values still says that the entity has the component |

Writing the same entity always gives the same text, so saving a level that did not change rewrites nothing, and a version control diff shows only what changed. Loading a level then saving it gives the same files, byte for byte. A component in a file that no registered type is named for is skipped with a warning; an object written in a newer format, or with an id the world already has, stops the load with an error.

## World Settings

Each level holds one object named "World Settings" with an `FLevelSettingsComponent`: the level's 2D plane (`TopDown` on XY, or `Side` on YZ), the background color where nothing is drawn, and notes for people. The editor makes it for a level that has none, edits it in the **World Settings** panel, and leaves it out of the Outliner. The game clears to the background when the level loads; the editor's view of the level uses it too, and looks at the level's plane when the level opens. `FLevel::FindSettings(World)` finds it.

## Entity ids and references

Every entity in a level has a lasting **id**, an `FEntityId` (a GUID). It keeps it through saving, loading, undo and Play; its handle, `FEntity`, lasts only as long as the world it is in. Entities that gameplay makes at run time have no id and are never saved.

| Call | Does |
| --- | --- |
| `Entity.GetId()`, `Entity.SetId(Id)` | the entity's id; the editor gives each entity it makes a new one |
| `World.FindById(Id)` | the entity with that id, or an invalid handle |
| `World.GetAuthoredEntities()` | every entity with an id |
| `FEntityId::New()`, `FEntityId::Parse(Text)`, `Id.ToString()` | make and read ids |

A component that points at another entity holds an `FEntityRef`, never an `FEntity`: the reference survives saving and Play, and files write the id. It is a [reflected property](Reflection.md#what-a-property-may-hold); Details shows the entity's name, with a menu of the world's entities.

```cpp
struct FTurretComponent final
{
    MPROPERTY(EditAnywhere)
    FEntityRef Target;
};

if (const FEntity Target = Turret.Target.Resolve(World); Target.IsValid()) { ... }
Turret.Target = FEntityRef::To(Ship);
```

## Loading and saving in code

| Call | Does |
| --- | --- |
| `Application.LoadLevel(LevelAsset)` | adds the entities of a level asset to the game's world; returns how many |
| `FLevel::Load(World, Types, LevelFile)` | the same, from a level file's path |
| `FLevel::WriteObject(Entity, Types)` | an entity's object file text |
| `FLevel::ReadObjects(World, Types, Texts)` | makes the entities of object texts, then gives them their parents |
| `FLevel::ReadObjectFiles(LevelFile)` | the texts of a level's object files |
| `FLevel::GetObjectsDirectory(LevelFile)`, `GetObjectFile(LevelFile, Id)`, `IsObjectFile(Path)` | where the files are |

`Types` is the application's [component registry](Reflection.md#components-in-tools): only registered components are written and read. A game registers its own components in a static `RegisterComponents`, so they are known before its startup level loads:

```cpp
class MMoonMinerGame final : public MGame
{
public:
    static void RegisterComponents(MComponentRegistry& Types)
    {
        Types.Register<FShipComponent>();
    }
};
```

## The startup level

The project file names the level the game starts in, by its asset id:

```toml
[Project]
StartupLevel = "8437ba77-c160-4d0c-8ef2-f05b77a9d783"
```

The game program registers the game's components, then the application loads the startup level into its world before the game's `OnStart`, so `OnStart` finds the level's entities. The editor opens the startup level in its edit world instead; **File → Set as Startup Level** writes the open level into the project file.

## In the editor

| Part | Does |
| --- | --- |
| **File** menu | New Level, Open Level (the project's levels, and Open Level… with Ctrl O), Save All (Ctrl S), Save Level as…, Set as Startup Level |
| **Save N** in the menu bar | how many objects differ from their files; it saves them |
| the Outliner | the level's name before the number of entities |
| the Content Browser | a level's tile; a double click opens it |
| "Save changes before closing?" | before New Level, another level or quitting would lose unsaved objects: **Save All**, **Don't Save** or **Cancel**, with the names of the unsaved objects |
| **Play** | copies the edit world into the play world, as the level would load, then runs the game's `OnStart` |

Opening or starting a level clears the edit world and the undo history. `-Level=Levels/Arena` opens a level other than the startup level when the editor starts.

## Commands

| Id | Title | Inputs | Does |
| --- | --- | --- | --- |
| `level.new` | New Level | `discard` | starts an empty level without a file |
| `level.open` | Open Level | `level` (required), `discard` | opens a level, such as `--level=Levels/Arena` |
| `level.saveAs` | Save Level as | `name` (required) | gives the level the folder `Levels/<name>`, makes it an asset, and writes every object |
| `file.saveAll` | Save All | | writes the objects that changed, and removes the files of deleted ones |
| `level.setStartup` | Set as Startup Level | | writes the open level into the project file |

`level.new` and `level.open` fail while the level has unsaved objects, unless `--discard` is given; the editor's menus ask first instead. See [Commands and Undo](Commands.md) for how commands run.
