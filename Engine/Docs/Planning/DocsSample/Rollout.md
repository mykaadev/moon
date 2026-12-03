# For the docs rollout

What changed during phases 2 to 4, to write once, in the sample's style, after step 20.

| Step | What to document |
| --- | --- |
| 2.2 | Details: a behavior's block has its on and off switch before its name; components come first, then behaviors in the order they run; **Add** has a Components and a Behaviors section |
| 2.3 | `OnValidate`: runs after an edit in Details, a property command, undo and redo, and reading a scene or prefab; add it to the World page's life table |
| 2.4 | Subsystem settings: a scene subsystem registers a settings struct with `RegisterSceneSettings`, edited in World Settings, read with `FScene::GetSettings<T>`; a session subsystem registers `TSetting`s, shown in Project Settings. Gravity moved to World Settings → Physics 2D |
| 2.5 | Behaviors read input: `GetWorld().GetSubsystem<MInput>()`, find actions in `OnSetup`, read them each step |
| 2.6 | Touch events: `GetEntity().FindOrAdd<FBody2DEvents>().OnTouchBegin.Add(this, &MShip::OnTouched)` in `OnSetup`; fired right after the physics step; bindings of removed behaviors go on their own; switched-off behaviors hear nothing; a destroyed entity gives no `OnTouchEnd` |
| 2.7 | Two behaviors of one type: the second is `Spinner-2` in files and commands, "Spinner (2)" in Details; **Add** always offers behaviors. `TBehaviorRef<T>`: a saved reference to another entity's behavior; its picker lists only entities that have one |
| 3.1 | Moon Miner: the run is a world subsystem; the ship has `MShipController` (reads Flight actions) and `MMiningLaser`; rocks, debris and the base are `MRock`, `MDebris` (hits from touch events) and `MBase` |
| 3.2 | Moon Miner: the run spawns from prefabs named in the scene's **Mining Run** settings (Ship, three rocks, Debris, Base); flight, laser and rock ore are behavior properties; `MApplication::RegisterEngineComponents`; the CLI now knows Flipbook |
| 3.3 | `TAssetRef<T>` (typed asset reference; AssetType from the class); `MSoundPlayer` world subsystem (listener at the camera, holds with pause, mute); `MAudio::SetPaused`; Moon Miner behaviors carry their own sounds; the View component names the HUD's font, arrow, screens, input and start/over sounds; GameData.toml and StartupData gone from Moon Miner (README still describes them); flame and crystal sizes are prefab data |
| 3.4 | Mining Run settings hold the rules' numbers (Field, Base, Mining, Oxygen, Hits) and Transient cheats (`bInfiniteOxygen`, `bNoDebrisHits`); `FSoundCue` (sound + volume); `MInput::GetActionKeys`, `FWidgetKeys` (`{Keys.Mine}` in widget texts); `MWidgetScreen::GetStyleColor`; Moon Miner's colors live in MoonMiner.style as `Color.*` styles |
| 4.1 | `MWorld` keeps an id map and a children index (`MEntity::GetChildren`); `RestoreEntity` is gone: undo finds entities by `FEntityId`, and an entity that comes back is a new entity with its old id (old handles stay invalid) |
| 4.2 | `MComponentRegistry::CopyParts(From, To, Ids)` copies saved values and remaps entity references; prefab instances and duplicates are copied through it instead of object text |
| 4.3 | Outliner builds its children, problems and unsaved flags once per frame (no row-by-row scans); the Instances panel's view is remade only after a command, an undo or a prefab reload (`MCommands::GetRunCount`, `MPrefabLibrary::GetForgetCount`) |
| 4.4 | `FTopDownPlane` replaced by `FScenePlane` (`FScenePlane::Of(World)`, `GetDepth`; side: 2D x = +Y, 2D y = +Z, depth X, angle = the right axis's roll); rendering, debug shapes, physics, sound and the editor viewport follow the scene's plane; `MEntity::ComputeWorldTransform`; bodies under parents simulate in world space. Mentions to update: Reference/World.md, Reference/Physics2D.md, Planning/Decisions/World.md |
| 4.2b | `FScene::CopyObjects` (copies objects with new ids, instance roots as new instances) and `FScene::ReadObjectsAsNew` (paste) replace `FScene::RenewIds`; prefab.create remaps references elsewhere in the scene to the new instance's ids; `MComponentRegistry::HasReferencesTo`/`RemapReferences` |
