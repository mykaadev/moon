# Engine documentation

New here? Read the guides in order, starting with **[1. Getting Started](Guides/01-GettingStarted.md)**. Each guide builds on the one before it and links to the next.

## Guides

Step-by-step pages: what to do, in what order.

| # | Guide | You learn to... |
| --- | --- | --- |
| 1 | [Getting Started](Guides/01-GettingStarted.md) | build the engine, open the Launcher, play the sample |
| 2 | [Creating a Project](Guides/02-CreatingAProject.md) | start a new game, from the Launcher or the terminal |
| 3 | [Writing Game Code](Guides/03-WritingGameCode.md) | read input, move things, draw, log, add a debug panel |
| 4 | [Adding Content](Guides/04-AddingContent.md) | add images, fonts and data files to a game, and draw them |
| 5 | [Building Tool UI](Guides/05-BuildingToolUI.md) | build debug panels and tool windows with the UI layer |
| 6 | [Writing Tests](Guides/06-WritingTests.md) | protect your game's rules with unit tests |
| 7 | [Adding a Module](Guides/07-AddingAModule.md) | split code into modules, in a game or in the engine |
| 8 | [Adding a Third-Party Library](Guides/08-AddingAThirdPartyLibrary.md) | use an external library |
| 9 | [Settings and the Console](Guides/09-SettingsAndConsole.md) | change settings while the game runs; add settings and console commands |
| 10 | [Input Actions](Guides/10-InputActions.md) | read actions instead of keys; keyboard, mouse and gamepad bindings in data |
| 11 | [Building on the World](Guides/11-BuildingOnTheWorld.md) | entities, components, behaviours and subsystems; sprites and cameras; headless tests |
| 12 | [Using the Editor](Guides/12-UsingTheEditor.md) | open a project's editor, add and move entities, play the game inside it, pause and step it |
| 13 | [Reflecting Components](Guides/13-ReflectingComponents.md) | mark a component's members with `MPROPERTY`, register it, and edit it in Details |
| 14 | [Commands and Undo](Guides/14-CommandsAndUndo.md) | build a scene with the command palette, the console and `-Exec`, then look at its history and undo it |
| 15 | [Making a Scene](Guides/15-MakingAScene.md) | save the edit world as a scene, look at its files, start the game in it, and point one entity at another |
| 16 | [Making a Prefab](Guides/16-MakingAPrefab.md) | make a prefab from an entity, place instances, apply one instance's change to all, nest prefabs, place a scene in a scene, and place a prefab from code |
| 17 | [Making Things Collide](Guides/17-MakingThingsCollide.md) | give entities bodies and colliders, build walls, add gravity, steer bodies and react to their hits from code |
| 18 | [Playing Sounds](Guides/18-PlayingSounds.md) | add a sound, hear it in the editor, play it once and in a loop, play it when bodies touch |

## Reference

How each part works. Look things up here; you do not need to read these in order.

| Reference | Covers |
| --- | --- |
| [Architecture](Reference/Architecture.md) | folders, modules, programs, how a game build includes the engine, the frame loop |
| [A Trip to the Moon](Reference/ATripToTheMoon.md) | what runs, in order, from a game's `main()` to its first behaviour, and where each step is in the code |
| [Build System](Reference/BuildSystem.md) | `engine_module`, `engine_program`, `engine_project`, configurations, `Build.sh` |
| [Core Types](Reference/CoreTypes.md) | `TArray`, `FString`, `TMap`, `TOptional`, `TUniquePtr`, `TResult`... and why the engine has its own |
| [Core Utilities](Reference/CoreUtilities.md) | logging, checks, errors, files and paths, GUIDs, command line, threading, math, random numbers |
| [World](Reference/World.md) | entities, components, behaviours, subsystems, transforms, sprites and cameras |
| [Reflection](Reference/Reflection.md) | `MPROPERTY` and `MSTRUCT`, property kinds, reading types, saving as TOML, the component registry |
| [Commands and Undo](Reference/Commands.md) | the command registry, every command, command lines, transactions, the palette and History |
| [Scenes](Reference/Scenes.md) | scene folders and object files, entity ids and references, the startup scene, saving in the editor |
| [Prefabs](Reference/Prefabs.md) | hierarchies of entities placed many times; instances that save only what differs; nesting, variants and scene instances; the prefab commands |
| [2D Physics](Reference/Physics2D.md) | bodies, colliders and sensors; one physics step; units and the plane; contacts |
| [Debug Drawing](Reference/DebugDraw.md) | categories of debug shapes that the console, a setting and the viewport switch; the physics' colliders and contacts; drawing from gameplay |
| [Audio](Reference/Audio.md) | sound assets, playing sounds once and in loops, the master volume, playing without an audio device |
| [The command-line tool](Reference/CLI.md) | `<Project>CLI`: the editor's commands without a window, one after another or in a session, with JSON results |
| [Input](Reference/Input.md) | actions, contexts and bindings in `.input` files; keyboard, mouse and gamepad |
| [Settings](Reference/Settings.md) | typed settings in layers: defaults, project and platform files, the user's file, the command line, the console |
| [Engine Module](Reference/EngineModule.md) | application, input, rendering (sprites, text, camera), the asset manager, audio, processes, file dialogs |
| [UI](Reference/UI.md) | the UI layer: style, fonts, icons and the widgets that every tool and debug panel uses |
| [Flipbooks](Reference/Flipbooks.md) | sprite sheet animation: `.flipbook` assets, the Flipbook component, sprite regions |
| [Game UI](Reference/GameUI.md) | a game's screens as data: anchored widgets in `.widget` files, styles, bindings and menus |
| [Assets](Reference/Assets.md) | asset ids, `.meta` files, the registry, data files, startup data, importing |
| [Projects and the Launcher](Reference/ProjectsAndLauncher.md) | `.project` files, templates, how the Launcher opens a project |
| [Editor](Reference/Editor.md) | `<Project>Editor`: the edit world and the play world, the viewport, Outliner, Details, Content Browser, the play commands |
| [Coding Standard](Reference/CodingStandard.md) | naming, formatting, comments, header layout, types, ownership, errors versus checks, code placement, tests |
| [Licenses](Reference/Licenses.md) | which licenses may come in, the notices every program ships with, checking a library before it comes in, writing our own from a model |

## Design

The [Engine Guide](Design/EngineGuide.md) is the long-term design: principles, the planned systems, and the [roadmap](Design/EngineGuide.md#14-roadmap) that says what is built and what comes next.

| Design | Covers |
| --- | --- |
| [UI Framework](Design/UIFramework.md) | the UI layer: decisions, what is built, what comes next |
| [Backlog](Design/Backlog.md) | designed or wanted work that waits for the foundations and the editor |
| [Stack status](Design/StackStatus.md) | every piece of the stack: built or not, used in the editor and Moon Miner, documented |
| [Feature Catalogue](Design/FeatureCatalogue.md) | planned and possible features, the libraries in use and the candidates, compared with other engines |
| [Tech Stack Evaluation](Design/TechStackEvaluation.md) | every area of the stack weighed (fit, speed, size, license, upkeep, own effort): keep, use, own or later, with the open questions |
| [Editor shell](Design/EditorShell.md) | the first editor: decisions, parts, what comes later |
| [Commands and undo](Design/CommandsAndUndo.md) | one command registry for menus, keys, the palette and the console; snapshots for undo |
| [Scenes](Design/Scenes.md) | one file per entity, lasting ids, Play from the edited scene |
| [World](Design/World.md) | the design of the world: who owns and steps it, behaviours and subsystems, and why |
| [The editor, step 6](Design/Editor.md) | what step 6 adds to the editor, in passes, and the decisions of each |
| [2D Physics](Design/Physics2D.md) | where the physics components live, the transform as the truth, the Physics tick group, units |
| [Moon Insights](Design/Insights.md) | the profiler: capture API, the Insights panel, the plan for the viewer |
| [Interface design canvas](Design/UI/README.md) | the approved screens and tokens for the editor and tools, as a local copy |

## Games

| Project | What it shows |
| --- | --- |
| `Projects/Sandbox` | the smallest game: a square that moves, a debug panel |
| [Moon Miner](../../Projects/MoonMiner/README.md) | a complete small game: sprites, text, a camera, game states, assets, rule tests |

## How these docs are written

The same rules apply to every new page:

- **Guides** are numbered in reading order: the file is `Guides/NN-Name.md` and the title is `# N. Name`. Under the title, a line names the guide's place (`Guide 3 of 8`) and links to the previous guide, the next guide and this index. The page ends with a `## Next` section that links to the next guide. A new guide goes where a reader needs it, and the guides after it are renumbered.
- **Guides say what you need first**, with links to the guides that teach it.
- **Link the page that explains a term** where the term first appears on a page: a type, a file format, a command-line option, a build function. Link to the exact section (`EngineModule.md#mrenderer`), not only to the page.
- **References** are not numbered. Each one explains one part of the engine and links to the guide that shows it in use.
- **Plain language:** short sentences, active voice, American spelling, as in the [Coding Standard](Reference/CodingStandard.md#language).
- **Explain, don't only list.** A page that introduces an idea answers three questions in order: how it works, why it works that way, and how to use it. Start from a concrete picture (the world as a table of rows and columns, a step as a list of stages), then the reasons, then the calls. Tables of calls come after the explanation, not instead of it.
- **Be honest about trade-offs.** Where a design gives something up, say what it gives, what it costs, and when the cost matters, so a reader knows where each part fits and where it does not.
- **Deep but simple.** Go as deep as a reader needs to use the part well and to avoid its traps, in the simplest words that are still exact. Cut anything a reader does not need.
- **Only this engine.** Explain the engine on its own terms. Never compare it with other engines, products or tools, nor describe it through them. A library the engine is built on is named where it matters, as a part of the engine, and its license is in [Licenses](Reference/Licenses.md).
- **Keep the docs alive.** A change to the code changes its docs in the same commit: what was true and is no longer goes, and nothing is described twice. One page explains each idea; others link to it.
