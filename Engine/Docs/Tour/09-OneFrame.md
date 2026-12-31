# One frame

<!-- route {"id": "frame", "family": "start"} -->

*One turn of the loop that runs the game.*

In each frame, the engine reads the input, moves the world, and draws it.

## [main() of the game](02-Startup.md#main-of-the-game)

<!-- stop {"id": "main-game"} -->

## [RunGameProgram](02-Startup.md#rungameprogram)

<!-- stop {"id": "run-game"} -->

## [MApplication::Run](02-Startup.md#mapplicationrun)

<!-- stop {"id": "run"} -->

## [RunFrame](02-Startup.md#runframe)

<!-- stop {"id": "frame"} -->

## Reading the events

<!-- stop {"id": "poll-events", "file": "Engine/Source/Engine/Platform/Private/Platform/Objects/MWindow.cpp", "from": "bool MWindow::PumpEvents(", "to": null, "mark": ["HandOutQueued", "SDL_PollEvent", "SDL_EVENT_QUIT", "HandOut(Event)", "ApplyHoldMouse"], "checked": "7e5144ce096e"} -->

The window collects every event since the last frame and hands each to the window's listeners: the interface, then the input. Keys, clicks and touches queued by an automated run go first, as if a person made them. The interface records that it keeps the keyboard, and the input skips those keys, so typing in a text box does not reach the game.

[`Engine/Source/Engine/Platform/Private/Platform/Objects/MWindow.cpp`](../../Source/Engine/Platform/Private/Platform/Objects/MWindow.cpp)

## From keys to actions

<!-- stop {"id": "actions", "file": "Engine/Source/Engine/Input/Private/Input/Objects/MInputActions.cpp", "from": "void MInputActions::Update(", "to": null, "mark": ["GetReadOrder()", "ReadBinding", "UpdateBinding", "FinishAction"], "checked": "9e5d96e996aa"} -->

The engine reads the active contexts in order of priority, and calculates the value of each action. A context can hide a key from the contexts below it. The actions of one context can share a key.

[`Engine/Source/Engine/Input/Private/Input/Objects/MInputActions.cpp`](../../Source/Engine/Input/Private/Input/Objects/MInputActions.cpp)

## RunFixedSteps

<!-- stop {"id": "fixed", "file": "Engine/Source/Engine/Application/Private/Application/Objects/MApplicationFrame.cpp", "from": "void MApplication::RunFixedSteps(", "to": null, "mark": ["TakeFixedSteps", "Client.OnFixedUpdate", "GameWorld->FixedUpdate"], "checked": "81b4630b6331"} -->

Physics and game rules run in steps of the same length, at any frame rate. A slow frame runs more steps, and a fast frame can run none. The engine keeps how far the time is between two steps, and the picture shows moving entities at that point, so they move smoothly.

[`Engine/Source/Engine/Application/Private/Application/Objects/MApplicationFrame.cpp`](../../Source/Engine/Application/Private/Application/Objects/MApplicationFrame.cpp)

## MWorld::RunStep

<!-- stop {"id": "run-step", "file": "Engine/Source/Engine/World/Private/World/Objects/MWorldSteps.cpp", "from": "void MWorld::RunStep(", "to": null, "mark": ["StartNew();", "PrePhysics", "ETickGroup::Physics", "PostPhysics", "ETickGroup::Late", "ApplyPendingDestroys"], "checked": "0c9fce1050dc"} -->

One step of the world starts the new behaviors, and then runs four groups: before physics, physics, after physics, and late. The world calculates the places of what moved before the physics group, before the late group, and once more at the end. A camera that moves last thus shows at the correct place. Entities leave the world only at the end, so no code uses one that is gone.

[`Engine/Source/Engine/World/Private/World/Objects/MWorldSteps.cpp`](../../Source/Engine/World/Private/World/Objects/MWorldSteps.cpp)

## [RunGroup](04-Behaviors.md#rungroup)

<!-- stop {"id": "run-group"} -->

## [UpdateFrame](07-TheEditor.md#updateframe)

<!-- stop {"id": "update"} -->

## RenderFrame

<!-- stop {"id": "render", "file": "Engine/Source/Engine/Application/Private/Application/Objects/MApplicationFrame.cpp", "from": "void MApplication::RenderFrame(", "to": null, "mark": ["PollChanges", "Desc.bDrawWorld", "DrawWorld(Client)", "Client.OnRender(*Renderer)", "RenderUI"], "checked": "324cc042da53"} -->

The engine finds the files that changed. The prefab library and the render assets forget or reload those files. Then the engine draws the world, and the interface on top.

[`Engine/Source/Engine/Application/Private/Application/Objects/MApplicationFrame.cpp`](../../Source/Engine/Application/Private/Application/Objects/MApplicationFrame.cpp)

## LGameDrawingLibrary::Draw

<!-- stop {"id": "game-draw", "file": "Engine/Source/Engine/Application/Private/Application/Libraries/LGameDrawingLibrary.cpp", "from": "FRenderFrame LGameDrawingLibrary::Draw(", "to": null, "mark": ["LRenderFramesLibrary::Build", "DrawMeshes(World, Frame)", "DrawSprites", "Client.OnRender(Renderer)"], "checked": "d566c21b155c"} -->

This function draws a game: the 3D meshes first, then the backdrop that the game draws itself, the light of a 2D scene, the sprites in it and the post processes over those, and what the game draws on top. Debug shapes come last. The editor viewport uses the same function.

[`Engine/Source/Engine/Application/Private/Application/Libraries/LGameDrawingLibrary.cpp`](../../Source/Engine/Application/Private/Application/Libraries/LGameDrawingLibrary.cpp)

## Submitting the frame

<!-- stop {"id": "submit", "file": "Engine/Source/Engine/Rendering/Private/Rendering/Vulkan/Objects/MVulkanFrames.cpp", "from": "void MVulkanFrames::Submit(", "to": "SubmitCommands(Slot)", "mark": ["BeginCommands", "RecordPasses", "RecordUI", "vkEndCommandBuffer", "SubmitCommands"], "checked": "5148498bd98b"} -->

Here the engine records the commands for the GPU: the copies of new data, the passes, the interface, and the copy to the window. Then it sends them all at the same time.

[`Engine/Source/Engine/Rendering/Private/Rendering/Vulkan/Objects/MVulkanFrames.cpp`](../../Source/Engine/Rendering/Private/Rendering/Vulkan/Objects/MVulkanFrames.cpp)
