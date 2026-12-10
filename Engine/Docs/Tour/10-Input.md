# Input

<!-- route {"id": "input", "family": "game"} -->

*From a key press to a moving camera.*

Events from the operating system become actions, and game code asks for the actions.

## [main() of the game](02-Startup.md#main-of-the-game)

<!-- stop {"id": "main-game"} -->

## [RunGameProgram](02-Startup.md#rungameprogram)

<!-- stop {"id": "run-game"} -->

## [MApplication::Run](02-Startup.md#mapplicationrun)

<!-- stop {"id": "run"} -->

## [RunFrame](02-Startup.md#runframe)

<!-- stop {"id": "frame"} -->

## [Reading the events](09-OneFrame.md#reading-the-events)

<!-- stop {"id": "poll-events"} -->

## Key state

<!-- stop {"id": "on-key", "file": "Engine/Source/Engine/Input/Private/Input/MInput.cpp", "from": "void MInput::OnKeyEvent(", "to": null, "mark": ["Current.Keys"], "checked": "09d71ef53fcd"} -->

Remembers each key as up or down, and keeps the state of the last frame. A key was just pressed if it is down now and was up then.

[`Engine/Source/Engine/Input/Private/Input/MInput.cpp`](../../Source/Engine/Input/Private/Input/MInput.cpp)

## [From keys to actions](09-OneFrame.md#from-keys-to-actions)

<!-- stop {"id": "actions"} -->

## [RunFixedSteps](09-OneFrame.md#runfixedsteps)

<!-- stop {"id": "fixed"} -->

## [MWorld::RunStep](09-OneFrame.md#mworldrunstep)

<!-- stop {"id": "run-step"} -->

## [RunGroup](04-Behaviors.md#rungroup)

<!-- stop {"id": "run-group"} -->

## Finding the actions

<!-- stop {"id": "camera-input", "file": "Engine/Source/Engine/Input/Private/Input/MFreeCamera.cpp", "from": "void MFreeCamera::OnSetup(", "to": null, "mark": ["FindAction("], "checked": "8c0d60ebc828"} -->

The free camera looks up its actions by name. It never mentions a key, so the same code works with a keyboard and a gamepad.

[`Engine/Source/Engine/Input/Private/Input/MFreeCamera.cpp`](../../Source/Engine/Input/Private/Input/MFreeCamera.cpp)

## [A behavior's update](04-Behaviors.md#a-behaviors-update)

<!-- stop {"id": "camera-cpp"} -->
