# The source tour

The tour explains how the engine works, one function at a time. Select a route, and follow it from the start of the program to one part of the engine. Each stop on the route is a short text with a link to the code.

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

You can also read the tour in a web browser, on the `/moon/` page of the portfolio, with the code beside the text.

## Writing it

- Each route is one page. Each stop is one heading with 1 to 3 short sentences.
- The hidden comment below a heading selects the lines of code that the stop shows. Keep it.
- A heading that is a link goes to a stop that a different route explains.
- Write for a visitor who does not know the engine. Write only about the engine.
