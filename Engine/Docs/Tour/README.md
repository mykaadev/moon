# The source tour

A walk through the engine's own code. Every route starts at `main()` and ends at one part of the engine; each of its stops is one function, with what it does.

## Routes

| Starts at | When | Routes |
| --- | --- | --- |
| Before main() | the build | [From source to program](01-FromSourceToProgram.md) |
| main() | the program starts | [Startup](02-Startup.md) |
| MApplication::Create | assets, modules, world | [Modules](03-Modules.md), [Behaviors](04-Behaviors.md), [Assets and their editors](05-AssetsAndTheirEditors.md) |
| MApplication::Run | the first scene, the editor | [Loading a scene](06-LoadingAScene.md), [The editor](07-TheEditor.md), [Editor panels](08-EditorPanels.md) |
| RunFrame | again and again | [One frame](09-OneFrame.md) |
| Input | at the start of a frame | [Input](10-Input.md) |
| Fixed steps | 60 times a second | [Physics](11-Physics.md) |
| Update | once a frame | [Play in the editor](12-PlayInTheEditor.md), [Undo](13-Undo.md), [Saving](14-Saving.md) |
| Render | at the end of a frame | [Rendering a mesh](15-RenderingAMesh.md), [Background loading](16-BackgroundLoading.md) |

The same tour, with the code beside the words, is on the portfolio's `/moon/` page.

## Writing it

Each route is one page, and each stop is one heading with a short text. The hidden comment under a heading names the lines of code the stop shows, so leave it in place. A heading that is a link is a stop another route already explains.

Write for visitors: plain, short, and about the engine only.
