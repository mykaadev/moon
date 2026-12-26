# Entity events

<!-- route {"id": "event", "family": "game"} -->

*From a touch to every behavior that listens.*

An event calls functions of behaviors that asked for it. A listener may destroy entities, also its own, and nothing after it breaks.

## [main() of the game](02-Startup.md#main-of-the-game)

<!-- stop {"id": "main-game"} -->

## [RunGameProgram](02-Startup.md#rungameprogram)

<!-- stop {"id": "run-game"} -->

## [MApplication::Run](02-Startup.md#mapplicationrun)

<!-- stop {"id": "run"} -->

## [StartRun](02-Startup.md#startrun)

<!-- stop {"id": "start-run"} -->

## [LoadScene](02-Startup.md#loadscene)

<!-- stop {"id": "load-scene"} -->

## A number for each behavior

<!-- stop {"id": "event-serial", "file": "Engine/Source/Engine/World/Private/World/Objects/MWorld.cpp", "from": "void MWorld::AttachBehavior(", "to": null, "mark": ["NextBehaviorSerial++", "BehaviorsBySerial.Add"], "checked": "6a503fe111a3"} -->

When a scene or your code puts a behavior on an entity, the world gives it a serial number. It never gives the same number again. A pointer can point at something new after the old thing is gone, but a number cannot. The events use this number.

[`Engine/Source/Engine/World/Private/World/Objects/MWorld.cpp`](../../Source/Engine/World/Private/World/Objects/MWorld.cpp)

## [RunFrame](02-Startup.md#runframe)

<!-- stop {"id": "frame"} -->

## [RunFixedSteps](09-OneFrame.md#runfixedsteps)

<!-- stop {"id": "fixed"} -->

## [MWorld::RunStep](09-OneFrame.md#mworldrunstep)

<!-- stop {"id": "run-step"} -->

## [StartNew](04-Behaviors.md#startnew)

<!-- stop {"id": "start-new"} -->

## Listening

<!-- stop {"id": "event-add", "file": "Engine/Source/Engine/World/Public/World/Types/TBehaviorEvent.h", "from": "void Add(BehaviorType* Behavior", "to": "Bindings.Add(MoveTemp(Binding));", "mark": ["Binding.Serial", ".*Method)(Arguments"], "checked": "6286452bfb13"} -->

A behavior adds one of its functions to an event, most often in OnSetup. The event keeps the serial number of the behavior and the function to call. It keeps no pointer to the behavior, so a listener that goes away does not have to say so.

[`Engine/Source/Engine/World/Public/World/Types/TBehaviorEvent.h`](../../Source/Engine/World/Public/World/Types/TBehaviorEvent.h)

## [One physics step](11-Physics.md#one-physics-step)

<!-- stop {"id": "phys-step"} -->

## [Collision events](11-Physics.md#collision-events)

<!-- stop {"id": "phys-events"} -->

## Broadcast

<!-- stop {"id": "event-fire", "file": "Engine/Source/Engine/World/Public/World/Types/TBehaviorEvent.h", "from": "void Broadcast(", "to": 14, "mark": ["RemoveAll", "const TArray<FBinding> Calls", "FindBehavior(Binding.Serial);"], "checked": "573b922a42cc"} -->

The event first forgets the listeners that are gone. Then it copies the list, because a listener may add or remove others while the calls run. The calls run at once, in the order in which the listeners were added.

Before each call it looks the behavior up again, because the call before can have changed everything. A behavior that is gone by now is not called, and neither is one that is off or whose entity is off.

[`Engine/Source/Engine/World/Public/World/Types/TBehaviorEvent.h`](../../Source/Engine/World/Public/World/Types/TBehaviorEvent.h)

## A listener that ends its entity

<!-- stop {"id": "event-coin", "file": "Projects/Playground/Source/Playground/Private/Playground/Round/Behaviors/BCoinBehavior.cpp", "from": "void BCoinBehavior::OnTouchBegin(", "to": null, "mark": ["CollectCoin", "SetActive(false)", ".Destroy()"], "checked": "bf4c72679673"} -->

A coin of the Playground hears that something touched it. It looks at who that was, counts the coin, plays a sound, and destroys its entity. It is safe to do this here, in the middle of a step.

It also switches the entity off. Destroy waits for the end of the step, but SetActive works at once. So if a second body touches the coin in the same step, that touch does not count.

[`Projects/Playground/Source/Playground/Private/Playground/Round/Behaviors/BCoinBehavior.cpp`](../../../Projects/Playground/Source/Playground/Private/Playground/Round/Behaviors/BCoinBehavior.cpp)

## Destroy waits

<!-- stop {"id": "event-destroy", "file": "Engine/Source/Engine/World/Private/World/Objects/MWorld.cpp", "from": "void MWorld::DestroyEntity(", "to": null, "mark": ["PendingDestroys.Add", "!bStepping"], "checked": "396c29d303b4"} -->

During a step, or during a loop over entities, Destroy only puts the entity on a list. The function that asked for it still runs, and its behavior is still there when it returns. Outside of both, the entity goes at once.

[`Engine/Source/Engine/World/Private/World/Objects/MWorld.cpp`](../../Source/Engine/World/Private/World/Objects/MWorld.cpp)

## The end of the step

<!-- stop {"id": "event-end", "file": "Engine/Source/Engine/World/Private/World/Objects/MWorld.cpp", "from": "void MWorld::ApplyPendingDestroys()", "to": "Registry.destroy(ToStorage", "mark": ["while (!PendingDestroys", "DestroyNow(Child)", "DetachBehavior", "ReleaseRemovedBehaviors"], "checked": "c53ab341da7c"} -->

After the last group of the step, the world destroys what is on the list. The children go first, then the behaviors, then the components. OnDestroy of a behavior may destroy more entities, so the loop goes on until the list stays empty. The memory of the behaviors is freed last of all.

[`Engine/Source/Engine/World/Private/World/Objects/MWorld.cpp`](../../Source/Engine/World/Private/World/Objects/MWorld.cpp)

## A behavior leaves

<!-- stop {"id": "event-detach", "file": "Engine/Source/Engine/World/Private/World/Objects/MWorld.cpp", "from": "void MWorld::DetachBehavior(", "to": "Behavior.OnDestroy();", "mark": ["BehaviorsBySerial.Remove", "Removed.Add", "OnDisable", "OnDestroy"], "checked": "9f775c1f6741"} -->

The serial number goes first. From this line on, no event finds the behavior. Then OnDisable and OnDestroy run, and there the behavior can still use its entity. The object itself moves to a list that keeps it alive, because a function of it can be the one that asked for all this.

[`Engine/Source/Engine/World/Private/World/Objects/MWorld.cpp`](../../Source/Engine/World/Private/World/Objects/MWorld.cpp)

## An event of your own

<!-- stop {"id": "event-own", "file": "Engine/Source/Features/Gameplay/Public/Gameplay/Characters/Behaviors/BCharacterBehavior.h", "from": "public: // Variables", "to": "TBehaviorEvent<float> OnLanded;", "mark": ["TBehaviorEvent<> OnJumped", "TBehaviorEvent<float> OnLanded"], "checked": "4cdb0f964614"} -->

An event is a public variable of a behavior or of a component. Include `World/Types/TBehaviorEvent.h`, and write in the brackets what the listeners receive. The character of the engine has two: OnJumped gives nothing, and OnLanded gives the speed of the fall. There is nothing to register.

To listen, another behavior finds the character in OnSetup and adds a function, such as `Character->OnLanded.Add(this, &BFootstepsBehavior::PlayLanding)`. The function returns nothing and takes exactly the types in the brackets, here one float. Only behaviors can listen. [Gameplay](../Technical/Gameplay.md#control-it-from-code) has the whole example.

[`Engine/Source/Features/Gameplay/Public/Gameplay/Characters/Behaviors/BCharacterBehavior.h`](../../Source/Features/Gameplay/Public/Gameplay/Characters/Behaviors/BCharacterBehavior.h)

## Firing it

<!-- stop {"id": "event-own-fire", "file": "Engine/Source/Features/Gameplay/Private/Gameplay/Characters/Behaviors/BCharacterBehavior.cpp", "from": "void BCharacterBehavior::Land(", "to": null, "mark": ["OnLanded.Broadcast"], "checked": "f6e9602033d9"} -->

Call Broadcast with the world and the values. Do it after the last line that changes your own state: a listener can call back into your behavior, and must find it complete. The character lands at the end of its step, so a listener that teleports it has the last word.

[World](../Technical/World.md#react-to-an-event) shows the listener's side, with a touch.

[`Engine/Source/Features/Gameplay/Private/Gameplay/Characters/Behaviors/BCharacterBehavior.cpp`](../../Source/Features/Gameplay/Private/Gameplay/Characters/Behaviors/BCharacterBehavior.cpp)
