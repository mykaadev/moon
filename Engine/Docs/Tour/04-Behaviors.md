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

## [StartModules](02-Startup.md#startmodules)

<!-- stop {"id": "modules-start"} -->

## [StartProject](02-Startup.md#startproject)

<!-- stop {"id": "project"} -->

## [Registering](03-Modules.md#registering)

<!-- stop {"id": "mod-all"} -->

## [A game's module](03-Modules.md#a-games-module)

<!-- stop {"id": "mod-game"} -->

## [A module's types](03-Modules.md#a-modules-types)

<!-- stop {"id": "types-list"} -->

## Register<T>()

<!-- stop {"id": "register-type", "file": "Engine/Source/Engine/World/Public/World/Registries/MComponentRegistry.h", "from": "void Register()", "to": "AddType(Type);", "mark": ["GetStruct<ComponentType>", "TIsDerivedFrom<ComponentType, BBehavior>", "Type.Find = &FindOn"], "checked": "7ee508084491"} -->

The registry stores how to find, add and remove one type on an entity. With that, the editor and the scene loader can use a component by its name.

[`Engine/Source/Engine/World/Public/World/Registries/MComponentRegistry.h`](../../Source/Engine/World/Public/World/Registries/MComponentRegistry.h)

## A behavior

<!-- stop {"id": "camera-h", "file": "Engine/Source/Features/Gameplay/Public/Gameplay/Cameras/Behaviors/BFreeCameraBehavior.h", "from": "class BFreeCameraBehavior final", "to": "float TurnRate", "mark": ["final : public BBehavior", "void OnSetup()", "void OnUpdate(", "MPROPERTY("], "checked": "dba460b8680f"} -->

The free camera of the engine is a behavior. It overrides the events that it needs, and each MPROPERTY value shows in the editor.

[`Engine/Source/Features/Gameplay/Public/Gameplay/Cameras/Behaviors/BFreeCameraBehavior.h`](../../Source/Features/Gameplay/Public/Gameplay/Cameras/Behaviors/BFreeCameraBehavior.h)

## MPROPERTY and reflection

<!-- stop {"id": "describe", "file": "Engine/Source/Programs/MoonBuild/ReflectionTables.cs", "from": "    static void WriteType(", "to": "        Bodies.Append(\"}\\n\").Append(End(Type.Condition))", "mark": ["DescribeMembers<", "TReflectedMember<", "SetProperty(List"], "checked": "852e3e655338"} -->

The build reads each MPROPERTY from your headers and writes a table for each type: its name, its properties and their specifiers. The comment above a property becomes its tooltip. The compiler sees the marks as nothing. `LReflectionLibrary::GetStruct` runs the table once, the first time a tool asks.

[`Engine/Source/Programs/MoonBuild/ReflectionTables.cs`](../../Source/Programs/MoonBuild/ReflectionTables.cs)

## The Details panel

<!-- stop {"id": "details-blocks", "file": "Engine/Source/Programs/Editor/Private/Editor/DetailsPanel/Libraries/LDetailsStepsLibrary.cpp", "from": "    // One block for each component, then", "to": "AddEditHooks(Data", "mark": ["Types.GetParts(Entity)", ".Struct = Type.Struct", ".Component = Part.Object", "AddEditHooks"], "checked": "0f66c25613a1"} -->

The Details panel makes one block for each component of the selected entity. It reads the list of properties, so a new component needs no interface code.

[`Engine/Source/Programs/Editor/Private/Editor/DetailsPanel/Libraries/LDetailsStepsLibrary.cpp`](../../Source/Programs/Editor/Private/Editor/DetailsPanel/Libraries/LDetailsStepsLibrary.cpp)

## StartNew

<!-- stop {"id": "start-new", "file": "Engine/Source/Engine/World/Private/World/Objects/MWorldSteps.cpp", "from": "void MWorld::StartNew()", "to": null, "mark": ["Behavior.OnSetup();", "Behavior.OnStart();"], "checked": "63ba03c19da8"} -->

New behaviors start in rounds. All of them run OnSetup before one of them runs OnStart, so OnStart can safely use the others.

[`Engine/Source/Engine/World/Private/World/Objects/MWorldSteps.cpp`](../../Source/Engine/World/Private/World/Objects/MWorldSteps.cpp)

## RunGroup

<!-- stop {"id": "run-group", "file": "Engine/Source/Engine/World/Private/World/Objects/MWorldSteps.cpp", "from": "void MWorld::RunGroup(", "to": null, "mark": ["ForEachSubsystem(Run, Group)", "Behavior.OnFixedUpdate", "Behavior.OnUpdate"], "checked": "adc51b481808"} -->

The subsystems run first, and then the behaviors, in the order that you added them. This loop calls OnUpdate and OnFixedUpdate, and skips the behaviors that are off. A behavior without an OnUpdate of its own is not in the list of that step, so it costs nothing there.

[`Engine/Source/Engine/World/Private/World/Objects/MWorldSteps.cpp`](../../Source/Engine/World/Private/World/Objects/MWorldSteps.cpp)

## A behavior's update

<!-- stop {"id": "camera-cpp", "file": "Engine/Source/Features/Gameplay/Private/Gameplay/Cameras/Behaviors/BFreeCameraBehavior.cpp", "from": "void BFreeCameraBehavior::OnUpdate(", "to": null, "mark": ["EditComponent<CTransformComponent>()", "Local.Location +="], "checked": "e579eae68da6"} -->

The behavior reads its input actions, and then turns and moves the camera. EditComponent gives the component to change, and marks it as changed.

[`Engine/Source/Features/Gameplay/Private/Gameplay/Cameras/Behaviors/BFreeCameraBehavior.cpp`](../../Source/Features/Gameplay/Private/Gameplay/Cameras/Behaviors/BFreeCameraBehavior.cpp)

## Your own behavior

<!-- stop {"id": "behavior-own", "file": "Projects/Playground/Source/Playground/Private/Playground/Round/Behaviors/BHintBehavior.h", "from": "class BHintBehavior", "to": null, "mark": [": public BBehavior", "void OnSetup()", "MPROPERTY("], "checked": "f84626f5f11a"} -->

This behavior of the Playground game shows a text while the player is near. The text is an MPROPERTY, so each hint in the scene has its own.

To add one of your own, make a header and a `.cpp` file in your module. Write a class that derives from BBehavior, with a name that starts with `B` and ends in `Behavior`, override the events that you need, and mark the values to edit with MPROPERTY. Build, and select **Add Component** in the Details panel. There is no list to change. [World](../Technical/World.md#write-a-behavior) shows each step, and [Properties](../Technical/Reflection.md) has all the marks.

[`Projects/Playground/Source/Playground/Private/Playground/Round/Behaviors/BHintBehavior.h`](../../../Projects/Playground/Source/Playground/Private/Playground/Round/Behaviors/BHintBehavior.h)
