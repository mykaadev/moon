# Answers to the two reviews

Lead architect, 2026-12-10. Every numbered point of `review-simplicity.md` (S1-S21) and `review-migration-risk.md` (R1-R38)
is listed with what changed in `Engine/Docs/Reference/Modules.md` (Modules) or `migration.md` (Plan), or why it was rejected.
Track ids are the new ones (M.1-M.23, T.1-T.24).

The owner's priority decides ties: he asked for the missing windows. The migration is kept only where it gives a window its
right home, and from M.7 on one agent slot always builds a tool.

## Simplicity review

| # | Point | Answer |
| --- | --- | --- |
| S1 | One hook; services as session subsystems | **Accepted.** One hook, `Register`. Services are session subsystems (`ESubsystemScope::Session`), found with `Session.Get<T>()`; `MServices`, `Services.Add` and `Startup`/`Shutdown` are gone; `Initialize`/`Deinitialize` on the subsystem. Combined with R6: a subsystem has a world `Group` or a host `Phase`. Track M.6 |
| S2 | Settings as reflected structs | **Accepted.** `MPROPERTY(Setting)` fields, `Register<FAudioSettings>({.Prefix, .Section})` in `Register`; the subsystem reads them in `Initialize` (which also fixes R3) and gets `OnSettingsChanged`. `TSetting<T>` stays for console-only values. Track M.8 |
| S3 | One debug-shapes path; empty `MDebugDraw` in Shipping | **Accepted.** No shape sources; `AddDebugShapes` only; `MDebugDraw` exists and is empty in Shipping. Track M.9 |
| S4 | `Get`, never `Find` | **Accepted.** Every program that links a module makes its registries, the CLI included (also R5). `Find<T>()` is gone from the page |
| S5 | Merge `MDocumentTypes` into `MAssetEditors` | **Accepted.** `FAssetEditorDesc::CreateDocument`. Track M.16 |
| S6 | One `MComponentEditors` + `MPropertyOptions` | **Accepted.** Visuals, place entries and Details customizations in one desc per component type; empty-entity placement is WorldEditor's. Editor registries: 3. Track M.22 (old E3 + E4) |
| S7 | Layout presets are files | **Accepted.** Scanned from `Config/Layouts/`; no registration call. Track M.4 |
| S8 | Change listeners where the kind is declared | **Accepted, as a subsystem virtual:** `OnAssetsChanged(TSpan<const FAssetId>)`. A desc field set in `Register` could not reach the cache, which is a subsystem made later; the virtual is the same shape as `AddDebugShapes`. Track M.15 |
| S9 | No literals as keys | **Accepted.** Keys are exported `FName` constants; markers take the constant; `Engine.Registrations` greps for a literal key. Titles and labels stay plain text: they are display, not keys |
| S10 | Duplicate is a crash; compare strings | **Accepted.** Check failure naming both modules outside Shipping; string compare on insert. Track M.2 |
| S11 | Freeze registries | **Accepted.** Frozen after `RegisterAll` + `Validate`. Track M.2 |
| S12 | Reflection checks registration | **Accepted**, merged with R18 into `Registries.Validate()` after all `Register` calls, plus the `Engine.Registrations` test |
| S13 | Editor module only with its first window | **Accepted, widened slightly:** born with its first tools-only part (window, document, thumbnail, cook, content check, editor command), since cook and checks also need a non-game home. Icon and hue are runtime desc fields; their names (`EUIIcon`, `EUIHue`) move to Core, the theme keeps the values. No InputEditor or Physics2DEditor until a tool needs one |
| S14 | Say what `Developer/` costs | **Accepted**, merged with R27: `F<Module>Developer::Register`, empty inline in Shipping; folder dropped per configuration. In Modules.md |
| S15 | Write each editor entry once | **Accepted.** M.17 writes entries straight into owners' editor modules; old E6 shrinks to M.23 cleanup |
| S16 | Fold the hook and settings into M0 | **Partly.** The final `Register` signature and every new module class are written once, in M.2. The behaviour changes are split as R35 asks: services (M.6) and settings (M.8) only add lines to those classes. Folding them into one track would not land green (R35) |
| S17 | Fewer registries, fewer tracks | **Accepted.** E4 folded into M.22; no `RegisterLayoutPreset`; M.15 is 2 days |
| S18 | Tool order | **Accepted.** T.10 Sound and T.14 HUD start after M.16/M.17 (no E6 wait); T.8 Import needs M.16 and M.18 only |
| S19 | Board first for tools with no board | **Accepted.** Marked **B**, step 1 is an approved board; boards are drawn from day 1 so they do not hold code back |
| S20 | Cut Modules.md | **Accepted.** One-line rule at the top; registry table replaced by three short lists; cost and checks in one closing section |
| S21 | The program's module class in the doc | **Accepted.** `MEditorShellModule` shown in Modules.md |
| S5 note (keys) | Three key kinds | **Accepted.** Two: a reflected type, or an `FName` constant. `FKindName` becomes `FName` (same compile-time hash), used for every non-type key |

## Migration-risk review

| # | Point | Answer |
| --- | --- | --- |
| R1 | Scan before kinds exist | **Accepted.** Startup order written in Modules.md; M.6 sets it in MApplication and MCliSession, M.11 passes the kinds; `FPhysics3DContentCheck` too |
| R2 | `MAssetRegistry::Create` takes the kinds; test helper | **Accepted.** `FTestRegistries::MakeWithLinkedModules` in M.2; 19 tests changed in M.11 |
| R3 | Settings before modules; no first `OnChanged` | **Accepted, through S2:** settings register in `Register` (before the host reads them, step 3 of the order); the subsystem reads the current value in `Initialize`, which is the "bind applies now" the review asks for. Exit test: saved `audio.Volume 0.3` plays at 0.3 |
| R4 | `MUIPanelRegistry` inside `MUIContext` | **Accepted.** Moved into `MRegistries` in M.2; `MUIContext::Create` takes it |
| R5 | `Get<MUIPanelRegistry>` in the CLI | **Accepted, second option:** the CLI makes every registry and never draws; `Engine.Registrations` and `registry.list` see panels there |
| R6 | Tick groups break frame order; `PostUpdate` does not exist | **Accepted.** `EFramePhase::{BeginFrame, AfterWorld, BeforeRender}`, real time, no world needed; `ETickGroup` for world work only; the example uses real names. M.6 exit: four `slomo 0` goldens, a sound with no world, input at `p.TimeScale 0.5` |
| R7 | `RegisterCommands` deleted before `MCommands` has a home | **Accepted.** The registry moves to Core in M.2; old hooks are deleted only in M.6 |
| R8 | Application uses Input until window events | **Accepted.** Window events are M.3, before M.6. The order table is the end state |
| R9 | Host services before startup | **Accepted.** The host seeds the session with `MWindow`, `MRenderer`, `MJobSystem`, `MSettings`, `MUIContext`, `MAssetRegistry`; listed in Modules.md |
| R10 | Kind spellings; case-insensitive | **Accepted.** `FName` hashes the lowercase form; `FromRuntime`; equality test in M.11 |
| R11 | Unknown kind loads and round-trips | **Accepted.** Raw name kept, warning only, saved back unchanged. M.11 |
| R12 | Skipped extensions are silent | **Accepted.** Importer logs them once; `Engine.Registrations` checks the CLI and editor link every kind-registering module |
| R13 | Cook key on raw meta bytes | **Accepted.** Key = source + canonical import settings; `ImportVersion` raised in its own commit; exit compares decoded data. M.18 |
| R14 | Save drops unknown sections | **Accepted.** Round-trip test, byte-equal. M.18 |
| R15 | Cook code in every game | **Accepted.** Runtime `FAssetKindDesc` vs tools `MAssetTools` (Authoring), filled from editor modules; Shipping link-map check for bc7enc and meshoptimizer |
| R16 | Texture and Mesh belong to Assets | **Accepted.** Modules.md fixed; Rendering owns Material and Shader |
| R17 | HeightMap kind clashes; loader move breaks Physics3D | **Accepted.** No HeightMap kind; `LoadHeightMap` stays in Assets as a typed Texture read |
| R18 | Markers checked too early | **Accepted.** `Validate()` after all `Register` calls |
| R19 | Scene field moves half specified | **Accepted.** `Format` number, upgrade step, `content.upgrade` over all samples, old-format fixture, per moving track (M.20 sprite sort, M.21 exposure and background) |
| R20 | Panel ids saved in layouts | **Accepted, alias table rejected.** Ids are frozen constants with today's strings and a test checks every preset id is registered. An alias table is code for a rename nobody plans; if one is ever needed, it is a format change like any other |
| R21 | Command-file reports as baseline | **Accepted.** Saved in M.1; every editor-touching track compares reports |
| R22 | Moon Miner has no goldens | **Accepted.** M.1 Baselines |
| R23 | View-mode and collider goldens missing | **Accepted.** M.1 |
| R24 | Exec goldens and Shipping | **Accepted.** M.12 exit: Exec goldens in Development; Shipping has no console |
| R25 | `Game.Modules` checks project modules only; list needs World | **Accepted.** List for every program that links Core; `Engine.ModuleOrder` test. M.2 |
| R26 | Programs must name feature modules | **Accepted.** In M.6's files, with a link-map check |
| R27 | `Developer/` symbols named by the module class | **Accepted.** Same as S14; generator expression per configuration. M.5 |
| R28 | Tools commands linked into Shipping | **Accepted.** Registered only from editor modules or `F<Module>Developer::Register`; registry test in M.12 |
| R29 | `MDebugDraw` absent in Shipping | **Changed per S3:** it exists and is empty, so `Get` is safe. The Shipping golden run stays in M.9's exit as the guard |
| R30 | Same-file parallel pairs | **Accepted, all ten.** Order now: M.2 owns the CLI/editor command wiring (old E0 ∥ M1); settings M.8 before kinds M.11; change notices M.15 before kind tools M.18; M.6 extracts the frame loop so M.9/M.14/M.15 do not share `MApplication.cpp`, and M.14 and M.15 still run apart; kind tools M.18 before render components M.21; content checks M.19 before M.21; golden-image capture logic moves in M.21 only; asset editors M.17 before M.21 and Sprites M.20 after M.17; component editors M.22 after Sprites M.20. "Parallel with" now means no shared file, except appended lines in module class files |
| R31 | M11 needs Physics3DEditor | **Accepted.** Rule: the first track that registers into an editor module creates it. M.19 creates Physics3DEditor |
| R32 | M12 needs RenderingEditor | **Accepted.** M.13 creates RenderingEditor |
| R33 | Tool-start tables disagree | **Accepted.** One column, "Can start after", is the only source; the second table is gone |
| R34 | Tile collision in Physics2D | **Accepted.** Sprites depends on Physics2D and fills a generic chain/polygon collider; order table updated |
| R35 | M0 too big | **Accepted.** Split into M.2 (base, behaviour-preserving) and M.6 (services, frame phases, old hooks deleted), with M.3 between |
| R36 | Duplicates depend on what is linked | **Accepted.** `Engine.Registrations` runs in `AllModulesTests`, linking every engine and project module |
| R37 | Registration order is not stable | **Accepted.** `GetAll()` order is not part of the contract; UI-facing lists sort by `MenuOrder`, then name |
| R38 | No rollback marker | **Accepted.** Format-changing tracks tag the commit before (`pre-M.20`) and add a Decisions row |
