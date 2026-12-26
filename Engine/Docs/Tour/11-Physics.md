# Physics

<!-- route {"id": "physics", "family": "game"} -->

*From a simulation step to a collision event.*

Physics runs in each fixed step of the world. It reads the entities, moves the bodies, and reports what touched.

## [main() of the game](02-Startup.md#main-of-the-game)

<!-- stop {"id": "main-game"} -->

## [RunGameProgram](02-Startup.md#rungameprogram)

<!-- stop {"id": "run-game"} -->

## [MApplication::Create](02-Startup.md#mapplicationcreate)

<!-- stop {"id": "create"} -->

## [StartModules](02-Startup.md#startmodules)

<!-- stop {"id": "modules-start"} -->

## [An engine module](03-Modules.md#an-engine-module)

<!-- stop {"id": "mod-physics"} -->

## [StartProject](02-Startup.md#startproject)

<!-- stop {"id": "project"} -->

## Physics joins the world

<!-- stop {"id": "phys-sub", "file": "Engine/Source/Features/Physics3D/Private/Physics3D/Subsystems/SPhysics3DSubsystem.cpp", "from": "void SPhysics3DSubsystem::RegisterSubsystem(", "to": null, "mark": ["RegisterSubsystem<SPhysics3DSubsystem>", "ETickGroup::Physics", ".UsedWith"], "checked": "c412d2f85b59"} -->

Physics joins the world as a subsystem. The world makes it only when an entity has a body or a collider.

[`Engine/Source/Features/Physics3D/Private/Physics3D/Subsystems/SPhysics3DSubsystem.cpp`](../../Source/Features/Physics3D/Private/Physics3D/Subsystems/SPhysics3DSubsystem.cpp)

## [MApplication::Run](02-Startup.md#mapplicationrun)

<!-- stop {"id": "run"} -->

## [RunFrame](02-Startup.md#runframe)

<!-- stop {"id": "frame"} -->

## [RunFixedSteps](09-OneFrame.md#runfixedsteps)

<!-- stop {"id": "fixed"} -->

## [MWorld::RunStep](09-OneFrame.md#mworldrunstep)

<!-- stop {"id": "run-step"} -->

## One physics step

<!-- stop {"id": "phys-step", "file": "Engine/Source/Features/Physics3D/Private/Physics3D/Subsystems/SPhysics3DSubsystem.cpp", "from": "void SPhysics3DSubsystem::OnFixedUpdate(", "to": null, "mark": ["TakeFromEntities", "StepPhysicsWorld", "WriteToEntities", "FireEvents"], "checked": "398652c646f8"} -->

One step reads the entities and pushes the bodies that your code asked to push. The Box3D library simulates them. Then the step writes the results back and reports the collisions.

[`Engine/Source/Features/Physics3D/Private/Physics3D/Subsystems/SPhysics3DSubsystem.cpp`](../../Source/Features/Physics3D/Private/Physics3D/Subsystems/SPhysics3DSubsystem.cpp)

## Entities to bodies

<!-- stop {"id": "phys-take", "file": "Engine/Source/Features/Physics3D/Private/Physics3D/Subsystems/SPhysics3DSubsystem.cpp", "from": "void SPhysics3DSubsystem::TakeFromEntities(", "to": null, "mark": ["WatchChanges", "TakeChanges", "TakeEntity(Entity"], "checked": "cf769d5d0c92"} -->

The world gives physics a list of the entities that changed. Physics reads only these, so a large scene that does not move costs little. When the gravity of the scene changes, the bodies at rest that it pulls wake up.

[`Engine/Source/Features/Physics3D/Private/Physics3D/Subsystems/SPhysics3DSubsystem.cpp`](../../Source/Features/Physics3D/Private/Physics3D/Subsystems/SPhysics3DSubsystem.cpp)

## Bodies to entities

<!-- stop {"id": "phys-write", "file": "Engine/Source/Features/Physics3D/Private/Physics3D/Subsystems/SPhysics3DSubsystem.cpp", "from": "void SPhysics3DSubsystem::WriteBody(", "to": null, "mark": ["SetIfChanged", "Velocity"], "checked": "460017e1dba4"} -->

Physics writes the new position and speed of a body to its entity. If a value is the same as before, physics does not write it.

[`Engine/Source/Features/Physics3D/Private/Physics3D/Subsystems/SPhysics3DSubsystem.cpp`](../../Source/Features/Physics3D/Private/Physics3D/Subsystems/SPhysics3DSubsystem.cpp)

## Collision events

<!-- stop {"id": "phys-events", "file": "Engine/Source/Features/Physics3D/Private/Physics3D/Subsystems/SPhysics3DSubsystemEvents.cpp", "from": "void SPhysics3DSubsystem::FireEvents(", "to": null, "mark": ["FireTouchBegin(World, Contact.A", "FireTouchEnd"], "checked": "ade46b30211f"} -->

After the simulation, physics tells both entities of each pair that they touched. At this time, your code can safely move or destroy them.

[`Engine/Source/Features/Physics3D/Private/Physics3D/Subsystems/SPhysics3DSubsystemEvents.cpp`](../../Source/Features/Physics3D/Private/Physics3D/Subsystems/SPhysics3DSubsystemEvents.cpp)

## Listening for a collision

<!-- stop {"id": "gate", "file": "Engine/Source/Features/Physics3D/Tests/MPhysics3DTest.h", "from": "class BPhysics3DTestGateBehavior", "to": "void OnLeft(FEntity Other)", "mark": ["OnTouchBegin.Add", "OnTouchEnd.Add"], "checked": "bcd12d14e710"} -->

This behavior, from the tests of the engine, counts what enters and leaves an area. It listens to the touch events of its entity.

[`Engine/Source/Features/Physics3D/Tests/MPhysics3DTest.h`](../../Source/Features/Physics3D/Tests/MPhysics3DTest.h)
