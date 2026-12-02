# Planning

The project's working notes: what comes next, what was researched, and why things were decided as they were. These pages are not part of the [documentation](../README.md), which explains the engine on its own; here, comparisons with other engines and products are welcome.

## Plans

| Page | Covers |
| --- | --- |
| [Engine Guide](EngineGuide.md) | the long-term design: principles, the planned systems, and the [roadmap](EngineGuide.md#14-roadmap) of what is built and what comes next |
| [Stack status](StackStatus.md) | every piece of the stack: built or not, used in the editor and Moon Miner, documented |
| [Backlog](Backlog.md) | designed or wanted work that waits, and the shortcuts the code takes, to weigh |

## Decisions

The record of each step's choices, with the reasons at the time. What is built is explained in the documentation; these pages keep how it came to be.

| Page | Covers |
| --- | --- |
| [World](Decisions/World.md) | the design of the world: who owns and steps it, behaviours and subsystems, and why |
| [Scenes](Decisions/Scenes.md) | one file per entity, lasting ids, Play from the edited scene |
| [Commands and undo](Decisions/CommandsAndUndo.md) | one command registry for menus, keys, the palette and the console; snapshots for undo |
| [2D Physics](Decisions/Physics2D.md) | where the physics components live, the transform as the truth, the Physics tick group, units |
| [Editor shell](Decisions/EditorShell.md) | the first editor: decisions, parts, what comes later |
| [The editor, step 6](Decisions/Editor.md) | what step 6 adds to the editor, in passes, and the decisions of each |
| [UI Framework](Decisions/UIFramework.md) | the UI layer: decisions, what is built, what comes next |
| [Moon Insights](Decisions/Insights.md) | the profiler: capture API, the Insights panel, the plan for the viewer |

## Research

| Page | Covers |
| --- | --- |
| [Feature Catalogue](Research/FeatureCatalogue.md) | planned and possible features, the libraries in use and the candidates, compared with other engines |
| [Tech Stack Evaluation](Research/TechStackEvaluation.md) | every area of the stack weighed (fit, speed, size, license, upkeep, own effort): keep, use, own or later, with the open questions |

## Design boards

| Page | Covers |
| --- | --- |
| [Interface design canvas](UI/README.md) | the approved screens and tokens for the editor and tools, as a local copy |
