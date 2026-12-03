# Backlog

## Waiting work

| Item | Why it waits | Needs |
| --- | --- | --- |
| Test runner panel: suites, smoke runs, screenshot compare | `Build.sh --test` covers it for now | a result format, the panel, screenshot compare |
| Splash screen while a project loads (approved board) | the Launcher works without it | a borderless window before the main one; loading steps reported as they run |
| Project screenshots as Launcher thumbnails | no project saves one yet | a game saves a screenshot on quit |
| More templates: 2D side view, 3D third person | their features come first | side view (done), 3D |
| Project-less editor, for engine content | each project has its own editor | a decision on where engine content lives |
| Players rebinding controls | no menu for it yet | a user layer for `.input` files, and a menu |
| More than one gamepad | no local multiplayer game | players, one gamepad each |
| Mouse movement and wheel as action axes | no game needs them | — |
| Textures load twice at start | small cost | the asset manager keeps the checked textures |
| Play in a new window | the application draws one window | several windows |
| Source control status in the editor | the branch shows in the status bar | a git status reader |
| Keyboard focus order per panel | scale and contrast are done | a focus order in the UI layer |
| Node graph widget | no material or behavior graph yet | 3D materials |
| Cheat commands that change game state | cheats are settings for now | console commands per game |
| Agent activity in the viewport | no MCP adapter yet | the MCP adapter |
| Ray and shape queries, joints, collision layers | Moon Miner needs none | — |
| Particles, 2D lights, tilemaps, skeletal animation, navigation, localization, plugins, networking | no game needs them yet | a game that does |

## Shortcuts to evaluate

| Shortcut | Where | What doing it right takes |
| --- | --- | --- |
| A reference inside an instance always reads as an override | `FScene` instance writing, `prefab.apply`, `prefab.revert` | compare and copy references through the map from prefab ids to instance ids |
| An instance whose prefab cannot load loses its overrides when saved | `FScene::ReadObjects`, `WriteObject` | keep unread overrides and write them back, or refuse to save that object |
| Lookups by name scan the whole world | `MWorld::Find` | a name index the world keeps |
| Component lists come from compiler type names, filtered by substrings | `MWorld::GetComponentNames` | mark internal components in the registry |
| EnTT is in a public header | `World/MWorld.h` | keep the storage behind a private implementation |
| Entity numbers ride in the physics' user-data pointers | `FBox2D::ToUserData` | a map from body to entity |
| A second behavior of one type is known by its place (`Spinner-2`) | `MComponentRegistry::GetParts`, scene files | a lasting id per behavior, saved with it |
| Screenshot and scripted-click options are in Shipping builds | `MApplication::ApplyCommandLine`, `ApplyScriptedClicks` | compile them out of Shipping |
| Assets drop only on the view and asset fields, not the Outliner | `SContentBrowserPanel::DrawTile`, `SViewportPanel::DrawPane` | the Outliner as a drop target |
| Asset pickers have no search | `SPropertyGrid::DrawAssetMenu` | a search field in the menu |
| Only the engine's asset fields name their kind | `FAssetId` properties without `AssetType` | name the kind on every reflected asset id |
| Details resets several entities to type defaults, not prefab values | `SDetailsPanel::DrawMany` | a base per entity |
| Prefab apply copies components through text | `CopyComponents` in the prefab commands | copy through reflection, as paste does |
| Apply changes other instances outside undo | `prefab.apply` | record its changes in the transaction |
| References between assets are found by searching text | `FAssetCommands::FindInText`, `entity.references` | an index of references built from reflection |
| A name is cleared so the uniqueness check skips the entity | `MakeUniqueName`, `edit.paste`, `prefab.place` | pass the entity to leave out; a name index |
| `property.set` writes first and rolls back from text; limits read vectors as float arrays | `SetOrReset`, `IsWithinLimits` | read into a temporary, check, then assign |
| The unsaved count writes the whole scene as text after each change | `MSceneDocument::GetUnsavedCount` | dirty marks from transactions |
| Play in the editor repeats the game's draw sequence; no scene background | `SViewportPanel` Play, `MEditor::Play` | one shared world-frame draw |
| A prefab tab with unsaved changes keeps old values when its files change | `MEditor::FollowContentChanges` | merge the outside change, or offer to reopen |
| Outside Linux, the file watcher lists every content file each second | `MFileWatcher::CompareStamps` | `ReadDirectoryChangesW`, or the scan on a worker |
| Rebuild and Restart links over the running editor | `MEditor::Restart` | on Windows, rename the running program before linking |
| Piloting writes two commands per move | `FViewport::UpdatePilot` | one transaction per pilot move |
| Insights' live link goes through files | `FInsightsLink` | a socket stream of new frames |
| Insights has no GPU, Assets or Memory channels | `FInsights::GetChannels` | GPU queries, asset-load zones, a memory tracker |
| Worker threads show as "Thread N" | `FInsights::GetThreadName` | name threads when they start |
| The same parsing and text in several places | `--location`, the clipboard header, build progress | one parser and one constant each |
| `Build.bat` has no `--target` | `Engine/Build.bat` | parse it as `Build.sh` does (roadmap 4.11) |
| SDL3 and Box2D are not `SYSTEM` headers | `Engine/ThirdParty/ThirdParty.cmake` | declare both `SYSTEM` (roadmap 4.11) |
| A moved project or engine keeps its old paths until `--clean` | `Build.sh` | reconfigure when the cached folders differ (roadmap 4.11) |
| Moon Miner's look is constants: stars, arrow | `MMoonMinerGame.h` | reflected fields on the View component |
| Moon Miner's HUD messages are worded in code | `MMoonMinerGame.cpp` | message nodes in `Hud.widget`, shown by flags |
