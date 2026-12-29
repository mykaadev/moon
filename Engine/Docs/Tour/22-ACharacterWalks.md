# A character walks

<!-- route {"id": "walk", "family": "game"} -->

*From a stick to feet on the stairs.*

A character is not pushed by forces. In each fixed step it asks the physics how far it can go, and stands exactly there.

## [main() of the game](02-Startup.md#main-of-the-game)

<!-- stop {"id": "main-game"} -->

## [RunGameProgram](02-Startup.md#rungameprogram)

<!-- stop {"id": "run-game"} -->

## [MApplication::Run](02-Startup.md#mapplicationrun)

<!-- stop {"id": "run"} -->

## [RunFrame](02-Startup.md#runframe)

<!-- stop {"id": "frame"} -->

## [From keys to actions](09-OneFrame.md#from-keys-to-actions)

<!-- stop {"id": "actions"} -->

## [UpdateFrame](07-TheEditor.md#updateframe)

<!-- stop {"id": "update"} -->

## From input to a wish

<!-- stop {"id": "walk-control", "file": "Engine/Source/Features/Gameplay/Private/Gameplay/Characters/Behaviors/BPlayerControlBehavior.cpp", "from": "void BPlayerControlBehavior::OnUpdate(", "to": null, "mark": ["GetYawOnly", "Character->Move", "Character->Jump"], "checked": "b43f72758fd6"} -->

The player control turns the stick by the direction of the camera, so that up on the stick is away from the camera. In a 2D scene, up on the stick is up in the picture. Then it tells the character where to go. Move, SetRunning, Jump and DropDown move nothing: they only store a wish, and the next fixed step reads it.

This has two uses. The character moves in fixed steps, whatever the frame rate is. And it does not know who asks, so code can drive it as well as a player.

[`Engine/Source/Features/Gameplay/Private/Gameplay/Characters/Behaviors/BPlayerControlBehavior.cpp`](../../Source/Features/Gameplay/Private/Gameplay/Characters/Behaviors/BPlayerControlBehavior.cpp)

## [RunFixedSteps](09-OneFrame.md#runfixedsteps)

<!-- stop {"id": "fixed"} -->

## [MWorld::RunStep](09-OneFrame.md#mworldrunstep)

<!-- stop {"id": "run-step"} -->

## [One physics step](11-Physics.md#one-physics-step)

<!-- stop {"id": "phys-step"} -->

## One step of the character

<!-- stop {"id": "walk-step", "file": "Engine/Source/Features/Gameplay/Private/Gameplay/Characters/Behaviors/BCharacterBehavior.cpp", "from": "void BCharacterBehavior::OnFixedUpdate(", "to": null, "mark": ["TakeGround", "Steer", "JumpOrFall", "MoveCharacter", "SetWorldPlace"], "checked": "31e60306b29d"} -->

The character runs after the physics of the same step, when crates and platforms are at their new places. It collects a wish: how far the ground carried it, how fast it wants to go, and if it jumps or falls. MoveCharacter answers with the place that it can reach, and what it touched on the way.

The entity needs a capsule collider and a kinematic body, of 3D or of 2D. Without them the log warns, and the character stays where it is.

[`Engine/Source/Features/Gameplay/Private/Gameplay/Characters/Behaviors/BCharacterBehavior.cpp`](../../Source/Features/Gameplay/Private/Gameplay/Characters/Behaviors/BCharacterBehavior.cpp)

## Standing on what moves

<!-- stop {"id": "walk-ground", "file": "Engine/Source/Features/Gameplay/Private/Gameplay/Characters/Behaviors/BCharacterBehavior.cpp", "from": "FVector BCharacterBehavior::TakeGround(", "to": null, "mark": ["InverseTransformPosition(Feet)", "Teleports != GroundTeleports", "GroundVelocity ="], "checked": "4cd1c578a22b"} -->

A character on a platform must go with it. It remembers where its ground was, and asks where that same point is now. The difference takes its feet along, for a lift and for a turning disk alike. If it jumps off, it keeps the speed of the ground.

A ground that teleports is different. It counts as having jumped away, and leaves the character behind.

[`Engine/Source/Features/Gameplay/Private/Gameplay/Characters/Behaviors/BCharacterBehavior.cpp`](../../Source/Features/Gameplay/Private/Gameplay/Characters/Behaviors/BCharacterBehavior.cpp)

## A jump that forgives

<!-- stop {"id": "walk-jump", "file": "Engine/Source/Features/Gameplay/Private/Gameplay/Characters/Behaviors/BCharacterBehavior.cpp", "from": "bool BCharacterBehavior::JumpOrFall(", "to": null, "mark": ["AirTime < Forgiveness", "JumpHeight", "JumpAge < Forgiveness"], "checked": "7fc4474fb4c6"} -->

Players press the button a little late at a ledge, and a little early before they land. Both still count for a short time: AirTime measures the first, and JumpAge the second.

You set how high it jumps, not how fast. The speed follows from the height and the gravity. It has a small correction for the length of the step, so a different step rate gives the same height.

[`Engine/Source/Features/Gameplay/Private/Gameplay/Characters/Behaviors/BCharacterBehavior.cpp`](../../Source/Features/Gameplay/Private/Gameplay/Characters/Behaviors/BCharacterBehavior.cpp)

## Walking on slopes and stairs

<!-- stop {"id": "walk-move", "file": "Engine/Source/Engine/World/Private/World/Solids/Objects/MCharacterMover.cpp", "from": "void MCharacterMover::Walk(", "to": null, "mark": ["Delta.Z =", "Slide(Start, Delta, true)", "StepUp(Start, Level)", "Drop(Location"], "checked": "cd078223a0c0"} -->

This is the move of a character that stands on the ground. In the air, Fly takes its place. Walk first tilts the way along the ground, so the character keeps its level speed uphill. Then it slides as far as it can. If it stops short, it tries to walk up a step. At the end it looks down by the height of a step, and stands on ground that it finds there. Without this last part, it would fly off the top of each stair on the way down.

[`Engine/Source/Engine/World/Private/World/Solids/Objects/MCharacterMover.cpp`](../../Source/Engine/World/Private/World/Solids/Objects/MCharacterMover.cpp)

## Sliding along walls

<!-- stop {"id": "walk-slide", "file": "Engine/Source/Engine/World/Private/World/Solids/Objects/MCharacterMover.cpp", "from": "FVector MCharacterMover::Slide(", "to": null, "mark": ["GatherPlanes", "Solve(Target - Place)", "Space.CastCapsule"], "checked": "f18513ea0f62"} -->

The mover collects the surfaces that the capsule touches. `Solve` finds the part of the way that does not go into any of them, and the physics sweeps the capsule along it. The mover only asks what is in the way, so the 2D and the 3D physics share it. The sweep stops at the first thing in the way, and then the loop begins again with the new surfaces.

A few turns are enough for a corner. On the way sideways, a slope that is too steep to stand on counts as an upright wall, so walking does not take the character up there.

[`Engine/Source/Engine/World/Private/World/Solids/Objects/MCharacterMover.cpp`](../../Source/Engine/World/Private/World/Solids/Objects/MCharacterMover.cpp)

## Up a step

<!-- stop {"id": "walk-stairs", "file": "Engine/Source/Engine/World/Private/World/Solids/Objects/MCharacterMover.cpp", "from": "TOptional<MCharacterMover::FStand> MCharacterMover::StepUp(", "to": null, "mark": ["FVector::Up() * Move.StepHeight", "Slide(FVector(From.X", "Drop(Over"], "checked": "80a040c80b44"} -->

To climb, it tries a different way: up as far as there is room, over, and down again. If it then stands on ground, this is where it goes. The walk takes this place only if it is farther than the slide came.

The foot of a capsule is round, and could roll onto an edge that is too tall. So the point that it touches must also be within the height of a step.

[`Engine/Source/Engine/World/Private/World/Solids/Objects/MCharacterMover.cpp`](../../Source/Engine/World/Private/World/Solids/Objects/MCharacterMover.cpp)

## The camera behind it

<!-- stop {"id": "walk-camera", "file": "Engine/Source/Features/Gameplay/Private/Gameplay/Cameras/Behaviors/BFollowCameraBehavior.cpp", "from": "void BFollowCameraBehavior::OnUpdate(", "to": null, "mark": ["ComputeDrawnTransform", "LMathLibrary::Exp(-FollowRate", "Sweep(Start", "Show("], "checked": "e7225af232e8"} -->

The camera runs once in each frame, in the last group. It follows the place where the picture shows the character, which is between two fixed steps, so the character does not shake in the picture. The exponent makes it catch up equally fast at any frame rate.

In a 2D scene it is done now, because nothing stands between the picture and you. In 3D, it then sweeps a ball from the character to its own place, and stops before a wall. It moves in at once, because nobody may see through the wall, and moves out slowly.

[`Engine/Source/Features/Gameplay/Private/Gameplay/Cameras/Behaviors/BFollowCameraBehavior.cpp`](../../Source/Features/Gameplay/Private/Gameplay/Cameras/Behaviors/BFollowCameraBehavior.cpp)

## Driving it from your code

<!-- stop {"id": "walk-own", "file": "Engine/Source/Features/Gameplay/Tests/CharacterTests.cpp", "from": "TEST_CASE(\"A character pushes a crate", "to": null, "mark": ["MakeCharacter", "Character.Move("], "checked": "051c08f3d0b2"} -->

In this test, one line of code takes the place of the player. For a character that walks by itself, make an entity with a capsule Collider 3D, a kinematic Body 3D and a Character, but no Player Control. In a behavior beside them, find the character with `FindBehavior<BCharacterBehavior>()`, and call Move with a direction in the world. It keeps that direction until you call Move again, with zero to stop.

Your module needs `"Gameplay"` in its Dependencies. [Gameplay](../Technical/Gameplay.md#control-it-from-code) lists what else a character does.

[`Engine/Source/Features/Gameplay/Tests/CharacterTests.cpp`](../../Source/Features/Gameplay/Tests/CharacterTests.cpp)

## Movement of your own

<!-- stop {"id": "walk-own-move", "file": "Engine/Source/Features/Physics3D/Tests/Physics3DCharacterTests.cpp", "from": "void Walk(const FVector& Velocity, int32 Steps)", "to": 16, "mark": ["MoveCharacter(Move", "Move.Location = Moved.Location", "Move.bOnGround = Moved.bOnGround"], "checked": "099886e7052c"} -->

If the character does not move as your game needs, write a behavior that uses the same mover. This helper of the tests of the engine is the whole idea: say where the middle of the capsule is and how fast it wants to go, call MoveCharacter once in each fixed step, and keep the answer for the next one. Gravity is your part, and so is all that makes the movement feel right.

MoveCharacter changes nothing in the world. In a behavior, set Move.Character to your entity, so that its own collider does not stop it, and put the new place into its transform. Run it in the group PostPhysics, as the character of the engine does. [3D Physics](../Technical/Physics3D.md#move-a-character) has the details.

[`Engine/Source/Features/Physics3D/Tests/Physics3DCharacterTests.cpp`](../../Source/Features/Physics3D/Tests/Physics3DCharacterTests.cpp)
