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

<!-- stop {"id": "on-key", "file": "Engine/Source/Engine/Input/Private/Input/Subsystems/SInputSubsystem.cpp", "from": "void SInputSubsystem::OnKeyEvent(", "to": null, "mark": ["Current.Keys"], "checked": "06f9516b3507"} -->

The engine stores if each key is up or down. It compares this with the frame before to find the keys that you pressed just now. A key that goes down and up in the same frame stays down for that frame, so no press is lost.

[`Engine/Source/Engine/Input/Private/Input/Subsystems/SInputSubsystem.cpp`](../../Source/Engine/Input/Private/Input/Subsystems/SInputSubsystem.cpp)

## Who gets a press

<!-- stop {"id": "press-owner", "file": "Engine/Source/Engine/Input/Private/Input/Objects/MPointers.cpp", "from": "bool MPointers::Begin(", "to": null, "mark": ["ClaimPointer"], "checked": "aecdc56cdd7a"} -->

A mouse button or a finger has a place, so it must be clear for whom it is. All that lies on the screen, such as a menu or a stick, offers itself in each frame that it shows. When a press goes down, the engine asks what lies on top first. The first one that claims the press keeps it until it goes up. If nobody claims it, it is for the game, and the actions read it as a click, a tap or a swipe.

[`Engine/Source/Engine/Input/Private/Input/Objects/MPointers.cpp`](../../Source/Engine/Input/Private/Input/Objects/MPointers.cpp)

## [From keys to actions](09-OneFrame.md#from-keys-to-actions)

<!-- stop {"id": "actions"} -->

## [RunFixedSteps](09-OneFrame.md#runfixedsteps)

<!-- stop {"id": "fixed"} -->

## [MWorld::RunStep](09-OneFrame.md#mworldrunstep)

<!-- stop {"id": "run-step"} -->

## [RunGroup](04-Behaviors.md#rungroup)

<!-- stop {"id": "run-group"} -->

## Finding the actions

<!-- stop {"id": "camera-input", "file": "Engine/Source/Features/Gameplay/Private/Gameplay/Cameras/Behaviors/BFreeCameraBehavior.cpp", "from": "void BFreeCameraBehavior::OnSetup(", "to": null, "mark": ["FindAction("], "checked": "972cbc5b136c"} -->

The free camera finds its actions by name and knows no keys. The names are properties, so you can choose other actions in the editor. The same code thus works with a keyboard and with a gamepad.

[`Engine/Source/Features/Gameplay/Private/Gameplay/Cameras/Behaviors/BFreeCameraBehavior.cpp`](../../Source/Features/Gameplay/Private/Gameplay/Cameras/Behaviors/BFreeCameraBehavior.cpp)

## [A behavior's update](04-Behaviors.md#a-behaviors-update)

<!-- stop {"id": "camera-cpp"} -->

## Your own action

<!-- stop {"id": "input-own", "file": "Projects/Playground/Source/Playground/Private/Playground/Game/Objects/MPlaygroundGame.cpp", "from": "TResult<void> MPlaygroundGame::SetUp(", "to": null, "mark": ["RequireActions", "FindAction(\"Quit\")", "ActivateContext"], "checked": "ec112203c372"} -->

The Playground game needs a few actions, and stops with an error if the input file does not have them. It finds each action once and keeps its id. An action works only while its context is on, so the game also turns on its context.

To add an action, open the input asset of your project in the Content Browser, add the action to a context, and give it keys. In your code, call FindAction one time, and then ask in each update, such as with WasActionPressed or GetAxis2D. FindAction gives an invalid id for a name that no file has. [Input](../Technical/Input.md#add-an-action) shows each step.

[`Projects/Playground/Source/Playground/Private/Playground/Game/Objects/MPlaygroundGame.cpp`](../../../Projects/Playground/Source/Playground/Private/Playground/Game/Objects/MPlaygroundGame.cpp)
