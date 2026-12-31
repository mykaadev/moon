# Finding entities

<!-- route {"id": "find", "family": "game"} -->

*From a component to every entity that has it.*

A world can hold many thousands of entities, and most code wants only a few of them. The world stores the components so that it can walk exactly these, and it remembers which ones changed.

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

## A component goes into its storage

<!-- stop {"id": "find-storage", "file": "Engine/Source/Engine/World/Public/World/Objects/MWorld.h", "from": "ComponentType& FEntity::AddComponent(ArgumentTypes&&", "to": null, "mark": ["Registry.emplace"], "checked": "fcfe8bcb9730"} -->

The world has one storage for each type of component, from the EnTT library. All transforms are side by side in one, and all colliders in another. AddComponent, which the loading of a scene and your code call, makes the new component inside the storage of its type. KeepStorage notes where that storage is, so that a later look at a component goes there directly.

An FEntity is only a pointer to the world and a number. The number has a generation in it, so the handle of an entity that is gone stays invalid when a new entity takes its place. Keep the handle, not a reference to a component: another component can move into its place when one is removed.

[`Engine/Source/Engine/World/Public/World/Objects/MWorld.h`](../../Source/Engine/World/Public/World/Objects/MWorld.h)

## [RunFrame](02-Startup.md#runframe)

<!-- stop {"id": "frame"} -->

## [RunFixedSteps](09-OneFrame.md#runfixedsteps)

<!-- stop {"id": "fixed"} -->

## [MWorld::RunStep](09-OneFrame.md#mworldrunstep)

<!-- stop {"id": "run-step"} -->

## [RunGroup](04-Behaviors.md#rungroup)

<!-- stop {"id": "run-group"} -->

## MWorld::Each

<!-- stop {"id": "find-each", "file": "Engine/Source/Engine/World/Public/World/Objects/MWorld.h", "from": "void MWorld::Each(", "to": null, "mark": ["Registry.view", "const ComponentTypes&", "ApplyPendingDestroys"], "checked": "23887e30251a"} -->

Each calls your function for every entity that has all the components you name. It walks only the smallest of their storages, and tests each entity there for the others. If one of the components is rare, the walk is thus short, however many entities the world has. An entity that is switched off is found too.

Your function gets the components as const, so that it cannot change one without the world hearing of it. It may destroy entities: they stay until the outermost loop ends, or until the step ends. It must not add or remove the components that the loop walks.

[`Engine/Source/Engine/World/Public/World/Objects/MWorld.h`](../../Source/Engine/World/Public/World/Objects/MWorld.h)

## Changing a component

<!-- stop {"id": "find-edit", "file": "Engine/Source/Engine/World/Public/World/Objects/MWorld.h", "from": "ComponentType& FEntity::EditComponent() const", "to": 16, "mark": ["->patch(", "== Value"], "checked": "e692a36e673a"} -->

To write, you ask for the component with EditComponent. It gives you the same component, but it first tells everyone who listens to the storage that this entity changes. SetIfChanged compares before it writes, so an equal value tells nobody.

[`Engine/Source/Engine/World/Public/World/Objects/MWorld.h`](../../Source/Engine/World/Public/World/Objects/MWorld.h)

## Watching for changes

<!-- stop {"id": "find-watch", "file": "Engine/Source/Engine/World/Public/World/Objects/MWorld.h", "from": "int32 MWorld::WatchChanges()", "to": null, "mark": ["Watch<ComponentTypes>(Number)", "AddExisting"], "checked": "1a75e6145b0d"} -->

Physics and the renderer keep copies of what the entities hold. To look at every entity for a difference would cost time also when nothing moves. So each of them asks one time for a change list of the component types that it uses.

The world then listens when one of these is added, edited or removed. A new list starts with every entity that has one of them, so its owner needs no special first pass.

[`Engine/Source/Engine/World/Public/World/Objects/MWorld.h`](../../Source/Engine/World/Public/World/Objects/MWorld.h)

## On the list one time

<!-- stop {"id": "find-list", "file": "Engine/Source/Engine/World/Private/World/Objects/MWorldChanges.cpp", "from": "void MWorld::AddToList(", "to": null, "mark": ["Changes.Listed[Index] != Handle", "Changes.Entities.Add"], "checked": "8fc82be6e8d4"} -->

An entity can change many times in a frame, but it must be on the list only once. Beside the list there is an array with one place for each entity number. One look there tells if the entity is on the list, so nothing is searched.

An entity that was destroyed is on the list too. Its reader tests IsValid, and lets go of what it made for it.

[`Engine/Source/Engine/World/Private/World/Objects/MWorldChanges.cpp`](../../Source/Engine/World/Private/World/Objects/MWorldChanges.cpp)

## [Entities to bodies](11-Physics.md#entities-to-bodies)

<!-- stop {"id": "phys-take"} -->

## Only what moved

<!-- stop {"id": "find-transforms", "file": "Engine/Source/Engine/World/Private/World/Objects/MWorldTransforms.cpp", "from": "void MWorld::UpdateWorldTransforms(", "to": null, "mark": ["ChangeLists[TransformChanges]", "UpdateListedTransform", "FindStaleTransform"], "checked": "6c3f6c1f8deb"} -->

The world uses a list of its own for the transforms. It computes the place in the world only for the entities on the list, and for the entities under them. A scene at rest computes nothing.

Such a list is only right if every write goes through the world. A debug build therefore compares all the transforms in each step, and stops at one that moved without a mark.

[`Engine/Source/Engine/World/Private/World/Objects/MWorldTransforms.cpp`](../../Source/Engine/World/Private/World/Objects/MWorldTransforms.cpp)

## A subsystem of your own

<!-- stop {"id": "find-own", "file": "Projects/Playground/Source/Playground/Private/Playground/Round/Subsystems/SRoundSubsystem.cpp", "from": "void SRoundSubsystem::RegisterSubsystem(", "to": 11, "mark": ["ETickGroup::PostPhysics", "RegisterSubsystem<SRoundSubsystem>", "Time +="], "checked": "5a5466e927de"} -->

Code that is about many entities, or about none, belongs in a subsystem. This one of the Playground counts the time and the coins of a round. To write one, derive a class from SSubsystem and override OnFixedUpdate or OnUpdate. It needs a constructor without arguments. Then register it as here. The build finds this function, so nothing calls it by hand.

Each world that plays now makes one, and runs it in the group that you chose. Any behavior finds it with `GetWorld().FindSubsystem<SRoundSubsystem>()`. [World](../Technical/World.md#share-data-between-many-entities) shows each step.

[`Projects/Playground/Source/Playground/Private/Playground/Round/Subsystems/SRoundSubsystem.cpp`](../../../Projects/Playground/Source/Playground/Private/Playground/Round/Subsystems/SRoundSubsystem.cpp)

## Walking entities each frame

<!-- stop {"id": "find-own-walk", "file": "Engine/Source/Engine/World/Private/World/Flipbooks/Subsystems/SFlipbooksSubsystem.cpp", "from": "void SFlipbooksSubsystem::OnUpdate(", "to": null, "mark": ["World.Each<CFlipbookComponent>", "EditComponent"], "checked": "4ca30dd48bd7"} -->

This subsystem of the engine plays the animations of sprites, and shows the pattern to copy: walk with Each, read the const component, and edit only the entities that need it. No entity needs an update function of its own.

It is registered with UsedWith and the type of its component. A world makes it when the first entity gets that component, so a game without such animations does not pay for it. Until then, FindSubsystem returns null. [World](../Technical/World.md#find-another-entity) has another example of Each.

[`Engine/Source/Engine/World/Private/World/Flipbooks/Subsystems/SFlipbooksSubsystem.cpp`](../../Source/Engine/World/Private/World/Flipbooks/Subsystems/SFlipbooksSubsystem.cpp)
