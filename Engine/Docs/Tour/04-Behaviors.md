# Behaviors

<!-- route {"id": "behavior", "family": "game"} -->

*Your gameplay code, from a C++ class to a moving entity.*

A behavior is a C++ class that runs on an entity. The editor shows its properties, and the scene file saves them.

## [main() of the editor](01-FromSourceToProgram.md#main-of-the-editor)

<!-- stop {"id": "main-ed"} -->

## [RunEditorShell](03-Modules.md#runeditorshell)

<!-- stop {"id": "run-ed"} -->

## [MApplication::Create](02-Startup.md#mapplicationcreate)

<!-- stop {"id": "create"} -->

## [StartProject](02-Startup.md#startproject)

<!-- stop {"id": "project"} -->

## [StartModules](02-Startup.md#startmodules)

<!-- stop {"id": "modules-start"} -->

## [Registering](03-Modules.md#registering)

<!-- stop {"id": "mod-all"} -->

## [A game's module](03-Modules.md#a-games-module)

<!-- stop {"id": "mod-game"} -->

## [A module's types](03-Modules.md#a-modules-types)

<!-- stop {"id": "types-list"} -->

## Register<T>()

<!-- stop {"id": "register-type", "file": "Engine/Source/Engine/World/Public/Components/MComponentRegistry.h", "from": "void Register()", "to": 24, "mark": ["GetStruct<ComponentType>", "TIsDerivedFrom<ComponentType, MBehavior>", "Type.Find = &FindOn"], "checked": "9cfbe5d5c43a"} -->

The registry stores how to find, add and remove one type on an entity. With that, the editor and the scene loader can use a component by its name.

[`Engine/Source/Engine/World/Public/Components/MComponentRegistry.h`](../../Source/Engine/World/Public/Components/MComponentRegistry.h)

## A behavior

<!-- stop {"id": "camera-h", "file": "Engine/Source/Engine/Gameplay/Public/Cameras/MFreeCamera.h", "from": "class MFreeCamera final", "to": "float TurnRate", "mark": ["final : public MBehavior", "void OnSetup()", "void OnUpdate(", "MPROPERTY("], "checked": "1994a8d4e24c"} -->

The free camera of the engine is a behavior. It overrides the events that it needs, and each MPROPERTY value shows in the editor.

[`Engine/Source/Engine/Gameplay/Public/Cameras/MFreeCamera.h`](../../Source/Engine/Gameplay/Public/Cameras/MFreeCamera.h)

## MPROPERTY and reflection

<!-- stop {"id": "describe", "file": "Engine/Source/Engine/Core/Public/Reflection/Library/FReflection.h", "from": "template for (constexpr std::meta::info Member", "to": "Property.Category =", "mark": ["template for", "annotations_of_with_type", "DescribeValue", "identifier_of(Member)"], "checked": "8143f4552780"} -->

The compiler runs this loop. It uses C++26 reflection to find each member with the MPROPERTY mark, and stores its name, type and category. The engine does not need a separate code generator.

[`Engine/Source/Engine/Core/Public/Reflection/Library/FReflection.h`](../../Source/Engine/Core/Public/Reflection/Library/FReflection.h)

## The Details panel

<!-- stop {"id": "details-blocks", "file": "Engine/Source/Programs/Editor/Private/DetailsPanel/Library/FDetailsSteps.cpp", "from": "    // One block for each component, then", "to": "AddEditHooks(Data", "mark": ["Types.GetParts(Entity)", ".Struct = Type.Struct", ".Component = Part.Object", "AddEditHooks"], "checked": "3827cdea236b"} -->

The Details panel makes one block for each component of the selected entity. It reads the list of properties, so a new component needs no interface code.

[`Engine/Source/Programs/Editor/Private/DetailsPanel/Library/FDetailsSteps.cpp`](../../Source/Programs/Editor/Private/DetailsPanel/Library/FDetailsSteps.cpp)

## StartNew

<!-- stop {"id": "start-new", "file": "Engine/Source/Engine/World/Private/World/MWorldSteps.cpp", "from": "void MWorld::StartNew()", "to": null, "mark": ["Behavior.OnSetup();", "Behavior.OnStart();"], "checked": "cb47dbe38080"} -->

New behaviors start in rounds. All of them run OnSetup before one of them runs OnStart, so OnStart can safely use the others.

[`Engine/Source/Engine/World/Private/World/MWorldSteps.cpp`](../../Source/Engine/World/Private/World/MWorldSteps.cpp)

## RunGroup

<!-- stop {"id": "run-group", "file": "Engine/Source/Engine/World/Private/World/MWorldSteps.cpp", "from": "void MWorld::RunGroup(", "to": null, "mark": ["ForEachSubsystem(Run, Group)", "Behavior.OnFixedUpdate", "Behavior.OnUpdate"], "checked": "e3cc14742fc9"} -->

The subsystems run first, and then the behaviors, in the order that you added them. This loop calls OnUpdate and OnFixedUpdate, and skips the behaviors that are off.

[`Engine/Source/Engine/World/Private/World/MWorldSteps.cpp`](../../Source/Engine/World/Private/World/MWorldSteps.cpp)

## A behavior's update

<!-- stop {"id": "camera-cpp", "file": "Engine/Source/Engine/Gameplay/Private/Cameras/MFreeCamera.cpp", "from": "void MFreeCamera::OnUpdate(", "to": null, "mark": ["EditComponent<FTransformComponent>()", "Local.Location +="], "checked": "6dd706d55437"} -->

The behavior reads its input actions, and then turns and moves the camera. Edit gives the component to change, and marks it as changed.

[`Engine/Source/Engine/Gameplay/Private/Cameras/MFreeCamera.cpp`](../../Source/Engine/Gameplay/Private/Cameras/MFreeCamera.cpp)
