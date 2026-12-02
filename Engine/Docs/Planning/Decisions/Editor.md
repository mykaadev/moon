# The editor, step 6

**Status:** passes 1 to 5 are built; the asset editors wait for their engine features. Roadmap step 6 grows the [editor shell](EditorShell.md) into the editor: one editor for 2D and 3D, gizmos, play in the editor, and asset editors in document tabs. Exit test: the editor and the command-line tool edit the same documents through the same commands.

Much of the step's surface was built with the foundations: the viewport with its tools, navigation gizmo and view menu, the Outliner, Details from reflection, the Content Browser, Play with Pause and Step, the command palette and History ([editor review](../UI/EditorReview.md)). This page orders what is left, from the design canvas's audit and its boards.

## Passes

| Pass | What | Board | Why in this order |
| --- | --- | --- | --- |
| 1 | **Debug drawing and Show flags**: colliders, moving bodies, triggers, contacts and velocities, in categories that the viewport's Show menu, the console and a setting switch; gameplay draws its own categories | DebugDraw | the physics is new, and its shapes are invisible without it; games and the editor need the same switches |
| 2 | **Many entities at once**: select several in the Outliner and the viewport, edit them together in Details, one undo step | Main, Inspector | every later tool works on a selection |
| 3 | **The prefab editor**: a prefab in a document tab of its own, edited through the same commands as a scene, and opened by the command-line tool too | PrefabEditor | the step's exit test: one document kind that both the editor and the tool open |
| 4 | **Play options and piloting**: simulate without the game's input, play from the view, time scale; look through any camera entity | Main | needs the selection and the play world as they are |
| 5 | **Split viewports and view bookmarks** | Main | cheap once a viewport is a reusable widget |

The sprite, flipbook and tilemap editors wait for their engine features (sprite sheets, animation, tilemaps), which come as Moon Miner or a template needs them.

## Pass 1: debug drawing

Built: [Debug Drawing](../../Reference/DebugDraw.md) describes the result. Every row that changed or is not saved in the editor now shows one mark, a blue dot at its left edge ([the changed mark](../../Reference/Editor.md#the-changed-mark)).

| Question | Decision | Why |
| --- | --- | --- |
| Who holds the switches and the shapes? | `MDebugDraw`, a session subsystem in the World module, which the application adds outside Shipping builds | gameplay reaches it from any world with `GetSubsystem`, and the switches outlive a play world |
| How long does a shape last? | until the start of the next fixed step | gameplay draws in its steps; a shape that lasted one frame would flicker when a frame has no step |
| Where do colliders come from? | the world renderer draws them from the components, with the same blending as sprites | they show in the editor's edit world, which never steps, as well as in play |
| What does the physics add? | contact points and velocities, after each step, when their categories are shown | only the physics knows them |
| How are categories switched? | the setting `debug.Show`, a list of names; the console command `show`; the viewport's Show menu | one list, saved between runs, the same in a game and in the editor |

## Pass 2: many entities at once

Built: [Many entities at once](../../Reference/Editor.md#many-entities-at-once) describes the result.

| Question | Decision | Why |
| --- | --- | --- |
| How is the selection kept? | a list in the editor, the primary one last; `GetSelection` still gives one entity, the primary | every single-entity tool keeps working unchanged; the last one picked is the one people expect a gizmo on |
| How do commands see it? | the command context has `GetSelectedEntities` beside `GetSelection`; commands with an entity list fall back to it | the command-line tool and tests have no selection and pass lists; the editor's keys and menus run the same commands |
| What does Details show for several? | the components they all have; a value that differs shows "Multiple Values" until clicked, then the primary's value | a field with one entity's value would look like everyone's; a click is the choice to make them equal |
| How is an edit to several undone? | one transaction that records every selected entity before the first change, with one command line per entity | one press is one change for the person, so one undo step; the lines replay it in the tool |
| Which tools carry the others? | Move, by the same distance in the world; Rotate and Scale act on the primary | moving a group is the common case; turning a group around a shared pivot needs a pivot choice, which comes with the gizmo's pivot options |
| Is selecting a command? | no: the console's `select` takes a list | selecting changes nothing in the world, so it stays out of the history and the command tool |

## Pass 3: the prefab editor

Built: [Prefab tabs](../../Reference/Editor.md#prefab-tabs), [the Instances panel](../../Reference/Editor.md#the-instances-panel) and [Editing a prefab on its own](../../Reference/Prefabs.md#editing-a-prefab-on-its-own) describe the result.

| Question | Decision | Why |
| --- | --- | --- |
| What is a prefab document? | the scene document with a kind: `MSceneDocument` opens a `.prefab` as well as a `.scene`, and writes it back as the same kind | one document kind that the editor and the command-line tool both open, which is the step's exit test |
| How does the tool open one? | `prefab.edit` opens it in the scene's place; the editor passes a function that opens a tab instead | the tool has one document; the command is the same either way |
| What does a tab hold? | `MEditorDocument`: a world, its undo history and its file; the commands work on the active tab's history | each tab undoes its own changes; panels need no change beyond asking for the active document |
| What happens to instances when a prefab saves? | `file.saveAll` saves the prefab through `FollowPrefabs`, so the scene's instances take the new values and keep their overrides | the same rule as Apply: editing the prefab updates every instance that did not override the value |
| How are overrides listed? | `FPrefabCommands::ListOverrides` compares each property as text, after mapping the prefab's references to the instance's ids | the scene file already saves overrides as text differences; one way to compare keeps both in step |
| What do Revert and Apply act on? | one value, through `--path` on the existing commands, run on the scene's history whichever tab is active | the Instances panel's rows are single values; the console and agents get the same power |
| Which board elements wait? | Simulate | it needs a physics step for a world that is not the game's; it comes with play options (pass 4) |

## Pass 4: play options and piloting

Built: [Play options](../../Reference/Editor.md#play-options) and [Piloting a camera](../../Reference/Editor.md#piloting-a-camera) describe the result.

| Question | Decision | Why |
| --- | --- | --- |
| What is Simulate? | Play that starts ejected: the game runs, its actions are muted, the view is the editor's | one mechanism, Eject, serves both; the game needs no simulate mode of its own |
| How are the game's controls taken away? | `MInput::SetActionsMuted`: actions read as idle, raw devices still update | games read actions; the developer tools' keys read raw devices and must keep working |
| How does a game learn where to start? | `MApplication::SetPlayStart`, which the game may read in `OnStart` | the engine cannot know what a game's player is; a game without one ignores it |
| Where does the free view start after Eject? | where the game's camera was, when it had shown; Simulate keeps the editor's view | the place being looked at stays put |
| How does piloting change the camera? | `property.set` on the camera's location and View Size when a drag or wheel turn ends | moves undo, and the console, the tool and agents see the same commands |
| What waits? | the prefab tab's Simulate; a new-window Play | each needs a second world stepped or drawn outside the game's, which the application has one of |

## Pass 5: panes and bookmarks

Built: [Panes and bookmarks](../../Reference/Editor.md#panes-and-bookmarks) describes the result.

| Question | Decision | Why |
| --- | --- | --- |
| Several viewport panels, or panes in one? | panes in the one Viewport panel, with one, two or four | the tools, snaps, Show flags and view mode stay shared, as people expect of one viewport; the commands have one viewport to act on |
| How does the library know which pane? | the panel selects a pane before drawing or rendering it; outside drawing, the active pane is selected | the library's functions keep working on one view, unchanged |
| Which pane takes the keys? | the one last pressed in, outlined | hover changes too often to aim a key at |
| What does Play show? | the game through its camera, over the whole panel | a game has one camera; ejecting brings the panes back |
| Where do bookmarks live? | the user's settings, by scene, nine slots | a bookmark is a person's way around a scene; in the scene file it would show as a change to everyone |

