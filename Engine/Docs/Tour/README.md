# The source tour

The tour explains how the engine works, one function at a time. Select a route, and follow it from the start of the program to one part of the engine. Each stop on the route is a short text with a link to the code. Many routes end with how to add a part of your own.

## Routes

| Starts at | When | Routes |
| --- | --- | --- |
| Before main() | the build | [From source to program](01-FromSourceToProgram.md) |
| main() | the program starts | [Startup](02-Startup.md), [Shaders that reload](26-ShadersThatReload.md) |
| MApplication::Create | assets, modules, world | [Modules](03-Modules.md), [Behaviors](04-Behaviors.md), [Assets and their editors](05-AssetsAndTheirEditors.md), [Work on all cores](35-WorkOnAllCores.md), [Settings and the console](36-SettingsAndTheConsole.md), [The window and the system](40-TheWindowAndTheSystem.md) |
| MApplication::Run | the first scene, the editor | [Loading a scene](06-LoadingAScene.md), [The editor](07-TheEditor.md), [Editor panels](08-EditorPanels.md), [One command everywhere](29-OneCommandEverywhere.md), [Testing the engine](38-TestingTheEngine.md) |
| RunFrame | again and again | [One frame](09-OneFrame.md), [Tracing a frame](33-TracingAFrame.md) |
| Input | at the start of a frame | [Input](10-Input.md) |
| Fixed steps | 60 times a second | [Physics](11-Physics.md), [Finding entities](17-FindingEntities.md), [Entity events](18-EntityEvents.md), [A character walks](22-ACharacterWalks.md), [Worlds from a seed](39-WorldsFromASeed.md) |
| Update | once a frame | [Play in the editor](12-PlayInTheEditor.md), [Undo](13-Undo.md), [Saving](14-Saving.md), [Saving a game](20-SavingAGame.md), [Playing a sound](21-PlayingASound.md), [Tools in the viewport](30-ToolsInTheViewport.md), [Editing any value](31-EditingAnyValue.md), [Importing a model](32-ImportingAModel.md), [Sculpting the ground](34-SculptingTheGround.md) |
| Render | at the end of a frame | [Rendering a mesh](15-RenderingAMesh.md), [Background loading](16-BackgroundLoading.md), [The game's interface](19-GameInterface.md), [What the camera sees](23-WhatTheCameraSees.md), [Shadows](24-Shadows.md), [Light on a pixel](25-LightOnAPixel.md), [Sky and clouds](27-SkyAndClouds.md), [Drawing sprites](28-DrawingSprites.md), [Memory on the graphics card](37-MemoryOnTheGraphicsCard.md), [Water that moves](41-WaterThatMoves.md) |

A heading that is a link goes to a stop that a different route explains.
