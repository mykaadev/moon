# Scenes

The fifth and last step of the foundations order (after [commands and undo](CommandsAndUndo.md)): the edit world is saved as a scene, a scene loads in the editor and in the game, and Play starts from the scene being edited. It completes the [Engine Guide](../EngineGuide.md#8-one-file-per-object)'s plan of one file per object and step 3's exit test of the roadmap. The [reference](../../Reference/Scenes.md) lists the files and the calls.

## Decisions

| Question | Decision | Why |
| --- | --- | --- |
| One file or many? | **one file per entity**, named by its id, in the scene's `Objects` folder; the scene file only names the scene | the Engine Guide's plan: two people can change two entities without a conflict, and a diff shows one entity |
| What does an object file hold? | `[Object]` (id, name, format, parent's id), then a `[Components.Name]` table per registered component with its non-default values | the Inspector board's format. The schema versions it also shows wait for the first change of a component's layout |
| How are components named in files? | by the type without `F` and `Component` | short and readable like the board's names, but from the C++ name, so changing a display name never breaks a file |
| How do entities point at each other? | a lasting `FEntityId` per authored entity, and `FEntityRef` for components; files write ids | handles are per world; ids survive saving, undo and Play. A GUID stays valid when an entity is renamed or moved, which a path would not |
| What does Save write? | only the objects whose text differs from what was loaded or saved, each replaced at once; files of deleted entities are removed | the deterministic writer makes comparing texts exact, so nothing else tracks changes |
| How does Play start? | the edit world is written and read into the play world, then the game's `OnStart` runs | Play needs its own copy, so the game can change it freely and stopping throws it away; going through the files' text makes Play load exactly what a saved scene would |
| How does the game know its components before its scene loads? | a static `RegisterComponents` on the game class, which `IMPLEMENT_GAME` hands to the program | `OnStart` comes after the scene loads, and the editor needs the game's components before any Play; one static function, called once at startup, is the simplest form |
| What of unsaved work? | the board's prompt, "Save changes before closing?", with Save All, Don't Save and Cancel, before New, Open or quitting; closing the window asks the client first | the ContextMenus board; work is never lost without a question |
| Where does it live? | files and loading in the World module, which the game uses; the open scene, Save and the commands in Authoring, which only tools link | a shipped game loads scenes but never saves them |

## The parts

```text
World (runtime)
├─ FEntityId, FEntityIdComponent      lasting ids; MEntity::GetId/SetId, MWorld::FindById, GetAuthoredEntities
├─ FEntityRef                         a reflected reference to an entity by its id
└─ FScene                             object files: WriteObject, ReadObjects, ReadObjectFiles, Load

Engine
└─ MApplication::LoadScene            the startup scene, before the client's OnStart

Authoring (tools)
├─ MSceneDocument                     the open scene: New, Open, Save, SaveAs, the unsaved objects
└─ FSceneCommands                     scene.new · scene.open · scene.saveAs · file.saveAll

EditorProgram
├─ MEditor                            opens the startup scene; Play copies the edit world; scene.setStartup
└─ SSceneDialogs                      Open Scene, Save Scene as, "Save changes before closing?"
```

## Next

Prefabs, which reuse a hierarchy of objects; several scenes at once; and the CLI, which edits scenes through the same commands (step 5 of the roadmap).
