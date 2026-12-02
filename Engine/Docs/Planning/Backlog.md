# Backlog

Work that is designed or wanted, but waits so that the foundations and the editor come first. Each item says where it came from and what it needs. When an item is picked up, it moves to the [roadmap](EngineGuide.md#14-roadmap) or a design page.

Larger features, with what comparable engines offer and the libraries that could help, are in the [Feature Catalogue](Research/FeatureCatalogue.md).

## Tools

| Item | From | Needs |
| --- | --- | --- |
| **Test runner panel**: suites, smoke runs, screenshot compare, over `Build.sh --test` | step 2; [TestRunner board](UI/README.md) | the suites and `-Play -Seed -Autopilot` exist; the panel, a result format and screenshot compare are new |
| **Moon Insights viewer**: a standalone program, `.mtrace` files, channels, live connection to a game | step 2; [Insights](Decisions/Insights.md) | the capture API and the overlay panel exist |
| **Read-only World panel** in the developer overlay | step 2 | declined for now; the editor's Outliner covers it |
| **Project screenshots** as Launcher thumbnails | [UI review](UI/Review.md#launcher) | a game saves a screenshot on quit; the Launcher's picture area shows it |
| **More templates**: 2D Side View, 3D Third Person | [UI review](UI/Review.md#launcher) | the side-view and 3D features they show; the Launcher's cards are ready for them |
| **Splash screen** while a project loads: the crescent with the name in lowercase ("moon") to its right, the current loading step, a percent and a thin progress line. Variations say what is happening: opening a project in the editor (blue), creating a project (green; the crescent fills as the project is made), starting a Development game (amber), a failed build (red; closes into the Launcher's Output). The Launcher's Open in Editor and Create Project show it | the user; Splash and Launcher boards in the [design canvas](UI/README.md), version 1796158220-1d73 | a borderless window shown before the main window; loading steps reported as they run; each step's time from the last open, to weight the bar. Shipping games show their own splash image instead |

## Gameplay and input

| Item | From | Needs |
| --- | --- | --- |
| **Cheat commands that change game state**, such as Moon Miner's `god` and `give ore` | step 2 | a way that adds no public function only for a cheat, as the coding standard asks; for example, cheats written as reflected settings the rules read |
| **Players rebinding controls**, with their bindings saved | step 2; [Input](../Reference/Input.md#what-comes-next) | a user layer for `.input` files, and a menu |
| **More than one gamepad**, for local multiplayer | step 2 | players and a gamepad per player |
| **Mouse movement and wheel as axes** | step 2 | no game needs them yet |

## Engine

| Item | From | Needs |
| --- | --- | --- |
| **Textures load twice at start**: Moon Miner checks each sprite texture by loading it and lets it go, and the world renderer loads it again on the first draw | [A Trip to the Moon](../Reference/ATripToTheMoon.md) | the asset manager keeps only weak references; keep the checked textures, or check without loading |

## Kept from earlier steps

| Item | From | Needs |
| --- | --- | --- |
| A **project-less editor**, to edit engine content without a game | the editor discussion | a decision before step 6; the plan builds one editor per project |

## Shortcuts to evaluate

Places where the code takes a shortcut or works around a missing piece, found by an audit of the engine, the editor and Moon Miner. Each says where it is, why it is a shortcut, what can go wrong, and the proper fix. They are kept here to be weighed, not fixed in passing.

### Engine runtime

| Shortcut | Where | Risk | Proper fix |
| --- | --- | --- | --- |
| **Instances are made through text**: each entity of a prefab is written as object text, every old id is replaced with the new one by string search, and the text is read back | `MPrefabLibrary::Instantiate` (World/Private/Prefab.cpp) | a string property that contains an id is changed too; every object is parsed several times, and the replace grows with the square of the prefab's size | copy components through reflection, and remap `FEntityRef` and parent values through an id map |
| **Ids are renewed by replacing text** for paste, duplicate and prefab creation | `FScene::RenewIds` (World/Private/Scene.cpp) | the same as above; an object whose header does not read keeps its id and fails later with a misleading message | read each object into its parts, remap the id fields, then write |
| **An instance whose prefab cannot load loses its overrides when saved**: it is read as a plain entity, and saving writes all its values and none of its overrides | `FScene::ReadObjects`, `FScene::WriteObject` | a prefab renamed or broken for a while deletes the instance's changes from disk | keep the unread overrides and write them back unchanged, or refuse to save that object until its prefab reads |
| **Lookups by id, name and parent scan the whole world** | `MWorld::FindById`, `Find`, `FindChild`, `DestroyNow` | loading, pasting and placing grow with the square of the entity count | keep an id map and a children index that the world updates |
| **The physics reads and writes the local transform as a place in the world** | `MPhysics2D` (Physics2D/Private/Physics2D.cpp) | a body on an entity with a parent is simulated in the wrong place, and written back there | convert through the world transform, or report bodies with parents as a problem |
| **The side-view plane is only half built**: scenes can choose it, but drawing, physics and picking always use the top-down plane | `EScenePlane::Side` and every use of `FTopDownPlane` | a side-view scene draws and collides on the wrong plane | send every plane conversion through the scene's plane, or hide `Side` until it works |
| **Component lists come from compiler type names**, filtered by substrings | `MWorld::GetComponentNames`, the Details panel's other components | names differ between compilers; a game component whose name contains "MEntity" disappears | mark internal components in the registry and list storages by type |
| **The ECS library is in a public header** | `World/MWorld.h` | every file that includes it compiles the library, and its types can reach game code | keep the storage behind a private implementation |
| **Entity numbers ride in the physics' user-data pointers** | `FBox2D::ToUserData` | a change to the handle's layout breaks contact lookup with no compile error | keep a map from body to entity |
| **Tools know one behaviour of each type per entity**: a behaviour type is registered as a component type, whose `Find` gives the first behaviour of that exact type | `MComponentRegistry::FindBehaviourOn`, `FScene` writing | a second behaviour of the same type, added in code, is not saved, shown or undone | give each behaviour on an entity its own key in the saved tables, such as `ShipController.2`, and address it by index in tools |
| **Finding a registered behaviour copies the entity's list and compares type ids** | `MComponentRegistry::FindBehaviourOn`, `MEntity::GetBehaviours` | Details and saving call it for every type of every entity; slow on entities with many behaviours | return the list by reference, and keep a type key on each behaviour |
| **The screenshot and scripted-click options are in Shipping builds** | `MApplication::ApplyCommandLine`, `ApplyScriptedClicks` | a shipped game accepts scripted input and writes screenshots | compile them out of Shipping |

### Authoring and editor

| Shortcut | Where | Risk | Proper fix |
| --- | --- | --- | --- |
| **Assets drop only on the view and on asset fields**: the Outliner takes no drops yet | `SContentBrowserPanel::DrawTile` (the source), `SViewportPanel::DrawPane` and `SPropertyGrid::DrawPicker` (the targets) | dragging a prefab onto an Outliner row does nothing, where a person expects it to go under that row | the Outliner as a target: on a row, place under it (`prefab.place --parent`); on its empty space, at the view's middle |
| **Asset pickers have no search**: the menu lists every asset of the kind, which is fine for Moon Miner's few dozen | `SPropertyGrid::DrawAssetMenu` | a project with hundreds of textures gets a long menu | a search field at the top of the menu, its text kept by the grid's library |
| **Only the engine's own asset fields name their kind**: `AssetType` is on the sprite's, the flipbook's and the flipbook component's ids; a field without it offers every asset | every `FAssetId` property without `AssetType` | a field that takes a sound offers textures too | name the kind on each reflected asset id; game fields too |
| **Making a prefab breaks references to the children**: they come back with ids derived from the root, not their old ids; reverting one reference property copies the prefab's own id | `prefab.create`, `prefab.revert --path` | an entity reference elsewhere in the scene points at nothing | remap the old ids to the new ones across the scene, and revert references through the same id map |
| **Details compares several entities with their defaults only**: with several selected, the changed marks and the arrow back ignore prefab values | `SDetailsPanel::DrawMany` | resetting a value of several prefab instances sets the type's default, not each prefab's value | give each entity its own base, and reset each to its own |
| **Components are copied by removing, adding and reading text** | `CopyComponents` in the prefab commands | values that are not written as text reset; a failed read leaves defaults without an error | copy property by property, remapping references, and report failures |
| **The root of a new prefab loses its parent by deleting text lines** | `RemoveHeaderLines` in `prefab.create` | a change to how objects are written keeps the parent in the prefab | clear the parent and folder on the copy before writing |
| **Apply changes other instances outside undo**, and the editor polls for such changes | `prefab.apply`; the editor counts frames to look for problems again | undoing an earlier step brings old prefab values back as overrides; the unsaved count goes stale | record apply's changes in a transaction, and count every world change |
| **Undo brings entities back by their storage slot** | `MTransactions`, `MWorld::RestoreEntity` | when another entity holds the slot, the scene comes back half restored; old handles turn valid again | key undo states by `FEntityId` and make new handles |
| **References between assets are found by searching text** | `FAssetCommands::FindInText`, `FindDependencies`, `entity.references` | lines inside multi-line values get wrong keys; an id inside a note counts as a reference; every edit reads every scene file while an asset is selected | an index of references built from reflected properties |
| **A name is cleared so the uniqueness check skips the entity itself** | `edit.paste`, `prefab.place`, `MakeUniqueName` | it relies on exact name matching, and each try scans the world | pass the entity to leave out, and keep a name index |
| **property.set writes first and rolls back from text**; the limit check reads vectors as float arrays | `SetOrReset`, `IsWithinLimits` in the world commands | a bad value for a whole struct can stay half written; the array read is undefined behavior | read into a temporary of the property's type, check it, then assign; check limits per member |
| **The unsaved count writes the whole scene as text after each change** | `MSceneDocument::GetUnsavedCount`, `GetUnsavedNames` | each edit costs more as the scene grows; a scene opened without settings gets new settings each time, never written | dirty marks from transactions; write new settings on the next save |
| **Play in the editor repeats the application's draw sequence**, and the play world never gets the scene's background | `SViewportPanel` (Play), `MEditor::Play` | the editor's Play looks different from the game; two places to change | one shared world-frame draw, and scene settings applied after any copy |
| **The Outliner compares every row with every other row and every problem, each frame** | `SOutlinerPanel` | the editor stutters with a few thousand entities | build the child map, problem set and unsaved set once per change |
| **View modes without the systems behind them**: Lighting paints sprites gray, Complexity estimates overdraw from bounding boxes | the viewport's view modes | they read as real diagnostics and are slow on large scenes | hide modes that have no system behind them |
| **A prefab tab with unsaved changes keeps its old values when its files change**, and only warns | `MEditor::FollowContentChanges` | saving it writes over the outside change | a merge of the outside change into the document, or a choice to reopen |
| **Outside Linux, the file watcher lists every content file once a second on the main thread** | `MFileWatcher::CompareStamps` | a large project hitches each second | Windows' change events (ReadDirectoryChangesW), or the comparison on a worker |
| **The Instances panel lists overrides every frame**, and reads every scene file every few seconds for the other scenes' counts | `FPrefabInstances::GetView` | slow with many instances or scenes | list overrides when the scene changes; count instances from an index of references |
| **A prefab tab cannot simulate**: the board's Simulate switch is not built | the prefab strip | people cannot see a prefab's physics without placing it in a scene and playing | step the prefab's world with physics of its own, beside the game's world |
| **Game widgets draw through the game renderer, not the UI layer**: the decision is one UI library, Dear ImGui under `SUI`, for tools and games; widget screens draw with `MRenderer` and the game's own fonts, because those fonts are not in ImGui's atlas | `MWidgetScreen::Draw` | two ways to draw text and boxes; the editor's UI scale and themes do not reach games | load game fonts into the UI layer and draw widget screens with it |
| **Flipbooks do not play in the editor's edit world** | `MFlipbooks`, the viewport | a flipbook's entity shows its sprite as authored until Play | a preview in the viewport that sets the drawn region without writing the edit world |
| **Widget screens do not scale, and menus take no mouse** | `MWidgetScreen`, Moon Miner | at other window sizes the layout keeps pixel sizes; a mouse cannot pick Start | a scale from a reference height; the input's mouse position for `FindButton` |
| **The Insights viewer has only the overlay panel's parts**: no sessions, trace channels, zoom and pan, Fit Frame, counters or log tabs, and Open lists only the traces folder | `Insights` program, `SDeveloperTools` | the board's viewer is not there yet; traces elsewhere open only by `-Trace` or `trace.open` | the viewer's own panels on the UI layer, after live streaming |
| **Rebuild and Restart links over the running editor**: on Linux the new file replaces the old; on Windows a running program cannot be overwritten | `MEditor::Restart` | the Windows build fails to link while the editor runs | build to a new folder or rename the running program before linking, as the Windows build comes |
| **Piloting writes two commands per move**, location and View Size, one undo step each | `FViewport::UpdatePilot` | a zoom and a pan in one drag take two undos | one transaction for a pilot move |
| **The same parsing and text written in several places** | `--location` in two commands, the clipboard header, the build progress | the copies accept different input and drift apart | one parser and one constant each |

### Build

| Shortcut | Where | Risk | Proper fix |
| --- | --- | --- | --- |
| **`Build.bat` has no `--target`** | `Engine/Build.bat`; `MProjectBuildTask` passes it on Windows too | on Windows, Build & Run in the editor builds the editor as well, under the running editor | parse `--target` in `Build.bat` as `Build.sh` does |
| **SDL3 and Box2D are not system headers** | `FetchContent_Declare` in `Engine/ThirdParty/ThirdParty.cmake` | a newer compiler's warning inside their headers would show in engine builds | declare both with `SYSTEM` |
| **A moved project or engine keeps its old paths** until `--clean` | `Build.sh` configures only when `build.ninja` is missing | the cached `ENGINE_DIR` and source paths point at the old place, and the build fails with a CMake cache message | reconfigure when the cached source or engine folder differs from the current one |

### Moon Miner

| Shortcut | Where | Risk | Proper fix |
| --- | --- | --- | --- |
| **The rocks, debris and base are dressed in C++**: their sprites, sizes and draw orders are constants; a failed prefab placement is stored without an error | `ResetRun` in MMoonMinerGame.cpp | art changes need a rebuild; a broken prefab fails a later frame | prefabs for each, as the ship has, and an error when placing fails |
| **The look writes over authored values every step**: the camera's view size, the crystal and flame sizes | `MMoonMinerLook` | editing those values in a prefab or the scene changes nothing in play | scale from the authored values, and keep the tuning in reflected properties |
| **The rules' and the look's tuning is constants**, with more numbers inline | `MMiningRun` (MMiningRun.h, MMiningRun.cpp), and the sprite sizes, stars and arrow of `MMoonMinerGame.h` | tuning needs a rebuild, and tools cannot change it | a reflected rules-settings struct held on an authored component or a data asset |
| **Content is looked up by string keys** in an untyped data file; the HUD font loads at three fixed sizes | `FMoonMinerContents::Load` | a wrong key or type shows only at start; each sprite is read twice | typed asset references as a reflected property kind (`TAssetRef<T>`) |
| **Sounds find events by comparing the run's state between steps**; the volumes are constants; loops keep playing while Play is paused | `MMoonMinerSounds` | a change to a visual timer silences a sound; a paused game hums | events from the run, volumes in data, and loops that stop when the world stops |
| **The HUD's colors, layout and key names are in code**, and the key names do not match the input file | the HUD drawing in MMoonMinerGame.cpp | rebinding leaves the title screen wrong | hints built from the input actions' bindings; colors and layout in a HUD style |
| **The run is found by scanning for any run component**, which can also be added to an authored entity | `FMiningRules::FindRun` | an authored run component can be picked up in play and fail a check | keep the active run in a world subsystem, and do not register runtime-only components |
