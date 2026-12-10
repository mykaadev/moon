# Behaviors

<!-- route {"id": "behavior", "family": "game"} -->

*Gameplay code, from C++ to the editor.*

A behavior is a C++ class that runs on an entity. Its properties reach the editor and the scene file by themselves.

## [main() of the editor](01-FromSourceToProgram.md#main-of-the-editor)

<!-- stop {"id": "main-ed"} -->

## [RunEditorProgram](03-Modules.md#runeditorprogram)

<!-- stop {"id": "run-ed"} -->

## [MApplication::Create](02-Startup.md#mapplicationcreate)

<!-- stop {"id": "create"} -->

## [StartProject](02-Startup.md#startproject)

<!-- stop {"id": "project"} -->

## [StartModules](02-Startup.md#startmodules)

<!-- stop {"id": "modules-start"} -->

## [Registering, then starting](03-Modules.md#registering-then-starting)

<!-- stop {"id": "mod-all"} -->

## [A game's module](03-Modules.md#a-games-module)

<!-- stop {"id": "mod-game"} -->

## [A module's types](03-Modules.md#a-modules-types)

<!-- stop {"id": "types-list"} -->

## Register<T>()

<!-- stop {"id": "register-type", "file": "Engine/Source/Engine/World/Public/Components/MComponentRegistry.h", "from": "void Register()", "to": 22, "mark": ["GetStruct<ComponentType>", "TIsDerivedFrom<ComponentType, MBehavior>", ".Find = &FindOn"], "checked": "a2b5da99486c"} -->

Stores how to find, add and remove one type on an entity. The editor and the scene loader can then work with a component by its name, without knowing its C++ type.

[`Engine/Source/Engine/World/Public/Components/MComponentRegistry.h`](../../Source/Engine/World/Public/Components/MComponentRegistry.h)

## A behavior

<!-- stop {"id": "camera-h", "file": "Engine/Source/Engine/Input/Public/Input/MFreeCamera.h", "from": "class MFreeCamera final", "to": "float TurnRate", "mark": ["final : public MBehavior", "void OnSetup()", "void OnUpdate(", "MPROPERTY("], "checked": "d2936ab1fb2c"} -->

The engine's free camera. A behavior derives from MBehavior and overrides the events it needs. Members marked MPROPERTY can be edited and are saved with the scene.

[`Engine/Source/Engine/Input/Public/Input/MFreeCamera.h`](../../Source/Engine/Input/Public/Input/MFreeCamera.h)

## MPROPERTY and reflection

<!-- stop {"id": "describe", "file": "Engine/Source/Engine/Core/Public/Reflection/Library/FReflection.h", "from": "template for (constexpr std::meta::info Member", "to": "Property.Category =", "mark": ["template for", "annotations_of_with_type", "DescribeValue", "identifier_of(Member)"], "checked": "2d2d044f11a7"} -->

This loop runs inside the compiler. Using C++26 reflection, it walks a class's members, keeps the ones marked MPROPERTY, and records the name, type and category of each. No code generator is involved.

[`Engine/Source/Engine/Core/Public/Reflection/Library/FReflection.h`](../../Source/Engine/Core/Public/Reflection/Library/FReflection.h)

## The Details panel

<!-- stop {"id": "details-blocks", "file": "Engine/Source/Programs/Editor/Private/DetailsPanel/Library/FDetailsSteps.cpp", "from": "    // One block for each component, then", "to": "AddEditHooks(Data", "mark": ["Types.GetParts(Entity)", ".Struct = Type.Struct", ".Component = Part.Object", "AddEditHooks"], "checked": "77d5463e751a"} -->

Shows one block for each component of the selected entity, made from its properties. No type needs any interface code of its own.

[`Engine/Source/Programs/Editor/Private/DetailsPanel/Library/FDetailsSteps.cpp`](../../Source/Programs/Editor/Private/DetailsPanel/Library/FDetailsSteps.cpp)

## StartNew

<!-- stop {"id": "start-new", "file": "Engine/Source/Engine/World/Private/World/MWorldSteps.cpp", "from": "void MWorld::StartNew()", "to": null, "mark": ["Behavior.OnSetup();", "Behavior.OnStart();"], "checked": "cb47dbe38080"} -->

New behaviors start in rounds: all of them get OnSetup before any gets OnStart. By OnStart, every entity is ready to be used.

[`Engine/Source/Engine/World/Private/World/MWorldSteps.cpp`](../../Source/Engine/World/Private/World/MWorldSteps.cpp)

## RunGroup

<!-- stop {"id": "run-group", "file": "Engine/Source/Engine/World/Private/World/MWorldSteps.cpp", "from": "void MWorld::RunGroup(", "to": null, "mark": ["ForEachSubsystem(Run, Group)", "Behavior.OnFixedUpdate", "Behavior.OnUpdate"], "checked": "e3cc14742fc9"} -->

Within a group, subsystems run first, then behaviors in the order they were added. Disabled behaviors and inactive entities are skipped. This loop calls each behavior's OnUpdate.

[`Engine/Source/Engine/World/Private/World/MWorldSteps.cpp`](../../Source/Engine/World/Private/World/MWorldSteps.cpp)

## A behavior's update

<!-- stop {"id": "camera-cpp", "file": "Engine/Source/Engine/Input/Private/Input/MFreeCamera.cpp", "from": "void MFreeCamera::OnUpdate(", "to": null, "mark": ["Edit<FTransformComponent>()", "Local.Location +="], "checked": "023e299e322e"} -->

Reads the player's input and moves the camera. Get reads a component, and Edit changes it and tells the engine that it changed.

[`Engine/Source/Engine/Input/Private/Input/MFreeCamera.cpp`](../../Source/Engine/Input/Private/Input/MFreeCamera.cpp)
