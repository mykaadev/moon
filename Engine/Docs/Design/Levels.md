# Levels

The fifth and last step of the foundations order (after [commands and undo](CommandsAndUndo.md)): the edit world is saved as a level, a level loads in the editor and in the game, and Play starts from the level being edited. It completes the [Engine Guide](EngineGuide.md#8-one-file-per-object)'s plan of one file per object and step 3's exit test of the roadmap. The [reference](../Reference/Levels.md) lists the files and the calls.

## Decisions

| Question | Decision | Why |
| --- | --- | --- |
| One file or many? | **one file per entity**, named by its id, in the level's `Objects` folder; the level file only names the level | the Engine Guide's plan, as Unreal's one file per actor: two people can change two entities without a conflict, and a diff shows one entity |
| What does an object file hold? | `[Object]` (id, name, format, parent's id), then a `[Components.Name]` table per registered component with its non-default values | the Inspector board's format. The schema versions it also shows wait for the first change of a component's layout |
| How are components named in files? | by the type without `F` and `Component` | short and readable like the board's names, but from the C++ name, so changing a display name never breaks a file |
| How do entities point at each other? | a lasting `FEntityId` per authored entity, and `FEntityRef` for components; files write ids | handles are per world; ids survive saving, undo and Play. Unreal keeps object paths; a GUID needs no path |
| What does Save write? | only the objects whose text differs from what was loaded or saved, each replaced at once; files of deleted entities are removed | the deterministic writer makes comparing texts exact, so nothing else tracks changes |
| How does Play start? | the edit world is written and read into the play world, then the game's `OnStart` runs | as Unreal copies the editor world for play in editor; going through the files' text makes Play load exactly what a saved level would |
| How does the game know its components before its level loads? | a static `RegisterComponents` on the game class, which `IMPLEMENT_GAME` hands to the program | `OnStart` comes after the level loads, and the editor needs the game's components before any Play. Unreal registers types when modules load; one static function is the simple form |
| What of unsaved work? | the board's prompt, "Save changes before closing?", with Save all, Don't save and Cancel, before New, Open or quitting; closing the window asks the client first | the ContextMenus board; work is never lost without a question |
| Where does it live? | files and loading in the World module, which the game uses; the open level, Save and the commands in Authoring, which only tools link | a shipped game loads levels but never saves them |

## The parts

```text
World (runtime)
├─ FEntityId, FEntityIdComponent      lasting ids; FEntity::GetId/SetId, MWorld::FindById, GetAuthoredEntities
├─ FEntityRef                         a reflected reference to an entity by its id
└─ FLevel                             object files: WriteObject, ReadObjects, ReadObjectFiles, Load

Engine
└─ MApplication::LoadLevel            the startup level, before the client's OnStart

Authoring (tools)
├─ MLevelDocument                     the open level: New, Open, Save, SaveAs, the unsaved objects
└─ FLevelCommands                     level.new · level.open · level.saveAs · file.saveAll

EditorProgram
├─ MEditor                            opens the startup level; Play copies the edit world; level.setStartup
└─ SLevelDialogs                      Open Level, Save Level As, "Save changes before closing?"
```

## Next

Prefabs, which reuse a hierarchy of objects; several levels at once; and the CLI, which edits levels through the same commands (step 5 of the roadmap).
