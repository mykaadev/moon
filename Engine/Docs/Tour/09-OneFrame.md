# One frame

<!-- route {"id": "frame", "family": "start"} -->

*What happens in every frame.*

The loop that everything else runs inside.

## [main() of the game](02-Startup.md#main-of-the-game)

<!-- stop {"id": "main-game"} -->

## [RunGameProgram](02-Startup.md#rungameprogram)

<!-- stop {"id": "run-game"} -->

## [MApplication::Run](02-Startup.md#mapplicationrun)

<!-- stop {"id": "run"} -->

## [RunFrame](02-Startup.md#runframe)

<!-- stop {"id": "frame"} -->

## Reading the events

<!-- stop {"id": "poll-events", "file": "Engine/Source/Engine/Platform/Private/Platform/MWindow.cpp", "from": "bool MWindow::PumpEvents(", "to": null, "mark": ["QueuedInputs", "SDL_PollEvent", "SDL_EVENT_QUIT", "HandOut(Event)", "ApplyHoldMouse"], "checked": "528a89fed5e2"} -->

Collects every event since the last frame and hands each to the window's listeners: the interface, then the input. Keys and text queued by an automated run go first, as if typed. The input skips what the interface keeps, so typing in a text box does not reach the game.

[`Engine/Source/Engine/Platform/Private/Platform/MWindow.cpp`](../../Source/Engine/Platform/Private/Platform/MWindow.cpp)

## From keys to actions

<!-- stop {"id": "actions", "file": "Engine/Source/Engine/Input/Private/Input/MInputActions.cpp", "from": "void MInputActions::Update(", "to": null, "mark": ["GetReadOrder()", "ReadBinding", "UpdateBinding", "FinishAction"], "checked": "e9918abdd55c"} -->

Game code asks for actions, such as Move, and contexts decide which keys feed them. The contexts are read by priority, and one can consume a key so those below never see it.

[`Engine/Source/Engine/Input/Private/Input/MInputActions.cpp`](../../Source/Engine/Input/Private/Input/MInputActions.cpp)

## RunFixedSteps

<!-- stop {"id": "fixed", "file": "Engine/Source/Engine/Application/Private/Application/MApplication.cpp", "from": "void MApplication::RunFixedSteps(", "to": null, "mark": ["TakeFixedSteps", "Client.OnFixedUpdate", "GameWorld->FixedUpdate"], "checked": "85addf8b9db1"} -->

Physics and game rules run 60 times a second at any frame rate. A slow frame may run several steps and a fast one none. The client steps first, then the world.

[`Engine/Source/Engine/Application/Private/Application/MApplication.cpp`](../../Source/Engine/Application/Private/Application/MApplication.cpp)

## MWorld::RunStep

<!-- stop {"id": "run-step", "file": "Engine/Source/Engine/World/Private/World/MWorldSteps.cpp", "from": "void MWorld::RunStep(", "to": null, "mark": ["StartNew();", "PrePhysics", "ETickGroup::Physics", "PostPhysics", "ETickGroup::Late", "ApplyPendingDestroys"], "checked": "9859554f7063"} -->

One step of the world. New behaviors start, then four groups run in order: before physics, physics, after physics, and late. Destroyed entities are removed at the very end, so nothing disappears while other code still uses it.

[`Engine/Source/Engine/World/Private/World/MWorldSteps.cpp`](../../Source/Engine/World/Private/World/MWorldSteps.cpp)

## [RunGroup](04-Behaviors.md#rungroup)

<!-- stop {"id": "run-group"} -->

## [UpdateFrame](07-TheEditor.md#updateframe)

<!-- stop {"id": "update"} -->

## RenderFrame

<!-- stop {"id": "render", "file": "Engine/Source/Engine/Application/Private/Application/MApplication.cpp", "from": "void MApplication::RenderFrame(", "to": null, "mark": ["PollChanges", "Desc.bDrawWorld", "DrawWorld(Client)", "Client.OnRender(*Renderer)", "RenderUI"], "checked": "a8de26ff8ef4"} -->

Picks up changed files, then draws. A game lets the application draw the world, while the editor draws it inside its viewport. The interface goes on top.

[`Engine/Source/Engine/Application/Private/Application/MApplication.cpp`](../../Source/Engine/Application/Private/Application/MApplication.cpp)

## FGameDrawing::Draw

<!-- stop {"id": "game-draw", "file": "Engine/Source/Engine/Application/Private/Application/Library/FGameDrawing.cpp", "from": "FRenderFrame FGameDrawing::Draw(", "to": null, "mark": ["FRenderFrames::Build", "DrawMeshes(World, Frame)", "DrawSprites", "Client.OnRender(Renderer)"], "checked": "a2c0e014e48e"} -->

What a game draws, in order: 3D meshes, sprites, then its own drawing. The editor's viewport uses it too.

[`Engine/Source/Engine/Application/Private/Application/Library/FGameDrawing.cpp`](../../Source/Engine/Application/Private/Application/Library/FGameDrawing.cpp)

## Submitting the frame

<!-- stop {"id": "submit", "file": "Engine/Source/Engine/Rendering/Private/Rendering/Vulkan/MVulkanFrames.cpp", "from": "void MVulkanFrames::Submit(", "to": "SubmitCommands(Slot)", "mark": ["vkBeginCommandBuffer", "RecordPasses", "RecordUI", "vkEndCommandBuffer", "SubmitCommands"], "checked": "8c334d7a5e37"} -->

Vulkan begins here. The CPU records a list of commands and hands it to the GPU. The functions named Record only write commands, which the GPU carries out later.

[`Engine/Source/Engine/Rendering/Private/Rendering/Vulkan/MVulkanFrames.cpp`](../../Source/Engine/Rendering/Private/Rendering/Vulkan/MVulkanFrames.cpp)
