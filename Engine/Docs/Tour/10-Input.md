# Input

<!-- route {"id": "input", "family": "game"} -->

*From a key press to a moving camera.*

The engine turns keys and sticks into named actions. Your code reads the actions, and does not know the keys.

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

<!-- stop {"id": "on-key", "file": "Engine/Source/Engine/Input/Private/Input/MInput.cpp", "from": "void MInput::OnKeyEvent(", "to": null, "mark": ["Current.Keys"], "checked": "987534a75d26"} -->

The engine stores if each key is up or down. It compares this with the frame before to find the keys that you pressed just now. A key that goes down and up in the same frame stays down for that frame, so no press is lost.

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

<!-- stop {"id": "camera-input", "file": "Engine/Source/Engine/Gameplay/Private/Cameras/MFreeCamera.cpp", "from": "void MFreeCamera::OnSetup(", "to": null, "mark": ["FindAction("], "checked": "7f548fc45871"} -->

The free camera finds its actions by name and knows no keys. The same code thus works with a keyboard and with a gamepad.

[`Engine/Source/Engine/Gameplay/Private/Cameras/MFreeCamera.cpp`](../../Source/Engine/Gameplay/Private/Cameras/MFreeCamera.cpp)

## [A behavior's update](04-Behaviors.md#a-behaviors-update)

<!-- stop {"id": "camera-cpp"} -->
