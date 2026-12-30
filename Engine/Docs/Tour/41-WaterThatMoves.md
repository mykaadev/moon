# Water that moves

<!-- route {"id": "water", "family": "picture"} -->

*From the points of a river to waves, color and a current that carries things.*

The waves that you see on water are not there. The surface is a mesh that stands still, and the waves are only in the light. So a flat ocean of any size has 512 triangles, and code can ask for the surface without knowing the waves.

## [main() of the game](02-Startup.md#main-of-the-game)

<!-- stop {"id": "main-game"} -->

## [RunGameProgram](02-Startup.md#rungameprogram)

<!-- stop {"id": "run-game"} -->

## [MApplication::Run](02-Startup.md#mapplicationrun)

<!-- stop {"id": "run"} -->

## [RunFrame](02-Startup.md#runframe)

<!-- stop {"id": "frame"} -->

## [UpdateFrame](07-TheEditor.md#updateframe)

<!-- stop {"id": "update"} -->

## [RunGroup](04-Behaviors.md#rungroup)

<!-- stop {"id": "run-group"} -->

## From a spline to pieces

<!-- stop {"id": "water-pieces", "file": "Engine/Source/Features/Water/Private/Water/Subsystems/SWaterSubsystem.cpp", "from": "    FWaterSource Source;", "to": "    Made.Surface->ShowAll();", "mark": ["MSplinePath(", "MakeShared<const FWaterSource>", "Body->GetPieces(*Made.Source)", "Partition.SetPieces("], "checked": "24a47b11c763"} -->

When the Water component or the spline beside it changes, this code runs. The body, such as a river or a lake, says which pieces its surface has. The [mesh partition](../Technical/MeshPartition.md) then builds the mesh of each piece on a worker thread. The source is shared and constant, so a build can still read it while you move the next point. Each piece carries a key made from its content, and a piece whose key is the same is not built again. A 2D scene needs no pieces: there the same source becomes one flat mesh, drawn among the sprites.

[`Engine/Source/Features/Water/Private/Water/Subsystems/SWaterSubsystem.cpp`](../../Source/Features/Water/Private/Water/Subsystems/SWaterSubsystem.cpp)

## The places of a river

<!-- stop {"id": "water-river", "file": "Engine/Source/Features/Water/Private/Water/Types/WaterBodies.cpp", "from": "TArray<FSplinePlace> FWaterRiver::GetPlaces(", "to": null, "mark": ["RiverPiece", "GetPartCount", "Piece * Steps + Step", "Source.Spline.GetPlace"], "checked": "16b352a8f9df"} -->

A long river has a piece about each 64 m, with a row of corners about each 2 m. Where two pieces meet, both take the last place from the same share of the length, so there is no gap. Make the river wider at its end, and the pieces far up keep their keys. Move its end, and all pieces are built again, because the length that they share is a different one. The texture runs along the flow, in meters: this is how the shader knows later which way is down the river.

[`Engine/Source/Features/Water/Private/Water/Types/WaterBodies.cpp`](../../Source/Features/Water/Private/Water/Types/WaterBodies.cpp)

## [RenderFrame](09-OneFrame.md#renderframe)

<!-- stop {"id": "render"} -->

## [The passes of a lit scene](15-RenderingAMesh.md#the-passes-of-a-lit-scene)

<!-- stop {"id": "record-lit"} -->

## A copy of what lies behind

<!-- stop {"id": "water-behind", "file": "Engine/Source/Engine/Rendering/Private/Rendering/Vulkan/Libraries/LVulkanSeeThroughLibrary.cpp", "from": "void LVulkanSeeThroughLibrary::CopyBehind(", "to": null, "mark": ["Images.BehindLight", "Images.BehindDepth", "EGpuUse::TransferRead", "vkCmdCopyImage"], "checked": "0587fb0c1cad"} -->

Water comes after everything solid. The shader of the water must not read the image that it draws into, so the engine first copies the light and the depth of the picture so far. The water then draws itself as a solid surface that looks up what is behind it. The copy happens only when the view sees water or glass. When it sees both, the engine first draws the glass that lies behind the water and copies the light once more. Water behind other water does not show.

[`Engine/Source/Engine/Rendering/Private/Rendering/Vulkan/Libraries/LVulkanSeeThroughLibrary.cpp`](../../Source/Engine/Rendering/Private/Rendering/Vulkan/Libraries/LVulkanSeeThroughLibrary.cpp)

## Waves that are only light

<!-- stop {"id": "water-waves", "file": "Engine/Source/Engine/Rendering/Shaders/Waves.slang", "from": "FWaves GetWaves(", "to": null, "mark": ["Index < Count", "sqrt(Gravity * Often)", "round(Speed * TimeAround", "exp(sin(Phase) - 1.0)", "Waves.Spread"], "checked": "6a48695fe3ab"} -->

This function gives the slope of the water at a point, and no height for the mesh. It adds up to 14 waves, each shorter and lower than the one before, and each in another direction. Long waves run faster than short ones, as on a real sea. The flow of a river pushes them along. The exponent makes narrow crests and wide hollows. A wave finer than a pixel would flicker, so it is left out of the slope and makes the surface rougher instead. The time starts again after 4096 seconds, and each wave turns a whole number of times until then, so you see no jump. The water of a 2D scene has the same waves, but only as many as show there. Seen from the side, they are its edge.

[`Engine/Source/Engine/Rendering/Shaders/Waves.slang`](../../Source/Engine/Rendering/Shaders/Waves.slang)

## The color of depth

<!-- stop {"id": "water-color", "file": "Engine/Source/Engine/Rendering/Shaders/SeeThrough.slang", "from": "// The ground's light, dimmed on its way up", "to": "float3 Light = lerp(Behind.Light * Through", "mark": ["Behind.Thick", "Material.Clearness", "GetMirrorShare", "GetMirrored", "+ Glint"], "checked": "d36941c09151"} -->

The depth behind the water, less its own, is how much water you look through. The light of the ground fades with it, fastest in the colors that the water lacks, so a shallow shore is clear and the deep is blue or brown. What is lost on the way is replaced with the color of the water in the light of the sun and the sky. Then the mirror comes on top: little when you look straight down, and most of the light when you look along the surface. The mirror shows what is in the picture, and the sky for the rest. Rough water mirrors only the sky.

[`Engine/Source/Engine/Rendering/Shaders/SeeThrough.slang`](../../Source/Engine/Rendering/Shaders/SeeThrough.slang)

## Asking for the surface

<!-- stop {"id": "water-ask", "file": "Engine/Source/Features/Water/Private/Water/Subsystems/SWaterSubsystem.cpp", "from": "TOptional<FWaterSurface> SWaterSubsystem::FindSurface(", "to": null, "mark": ["InverseTransformPosition(Point)", "Body->FindSurface", "Made.Values.Level", "Found.Velocity", "bNearer"], "checked": "7275b4fabcde"} -->

Code does not ask the mesh. It asks the body, which knows its shape as a formula: the outline of a lake, or the nearest place of a spline. The answer has the location, the way the surface faces and the speed of the flow. Water can lie over water, such as a pool on a roof above a lake. So the function takes the lowest surface over the point, and only without one the highest below it. In a 2D scene seen from the side, it asks what one sees of the body there. In one seen from above, the depth is the distance from the shore. Things that float ask this in each step, and so can the code of a game. The waves are not in the answer, because they are not in the shape: `GetWaveHeight` below adds them, with the same formula as the shader.

[`Engine/Source/Features/Water/Private/Water/Subsystems/SWaterSubsystem.cpp`](../../Source/Features/Water/Private/Water/Subsystems/SWaterSubsystem.cpp)

## The water in your code

<!-- stop {"id": "water-use", "file": "Engine/Source/Features/Water/Tests/WaterTests.cpp", "from": "TEST_CASE(\"A river runs down its spline in pieces", "to": "CHECK_FALSE(Test.Waters->FindSurface(FVector(10000.0f, 400.0f, 0.0f)).IsSet());", "mark": ["FWaterRiver()", "Water.Look.Flow = 150.0f", "FindSurface(FVector(10000.0f, 100.0f, 0.0f))", "Velocity.X > 140.0f"], "checked": "d68ae272b6ae"} -->

A test of the engine shows all of it: make a river, ask at a point, and read the height and the speed. No body floats by itself, so your code decides what the water does. In a behavior:

1. Get the water with `GetWorld().FindSubsystem<SWaterSubsystem>()`. It is null until the world has its first water.

2. Call `GetDepth` with the place of the body. Out of the water it is 0.

3. In the water, push the body up by its depth, and bring its speed nearer to the `Velocity` of the surface, so that the current carries it.

Add `Water` to the `Dependencies` of your module. The answer leaves out waterfalls. [Ask for the water in code](../Technical/Water.md#ask-for-the-water-in-code) has the lines for this.

[`Engine/Source/Features/Water/Tests/WaterTests.cpp`](../../Source/Features/Water/Tests/WaterTests.cpp)

## A body of your own

<!-- stop {"id": "water-own", "file": "Engine/Source/Features/Water/Private/Water/Types/WaterBodies.cpp", "from": "TArray<FMeshPiece> FWaterRectangle::GetPieces(", "to": 28, "mark": ["Piece.Key", "MakePiece", "LWaterMeshesLibrary::MakeSheet", "FWaterRectangle::FindSurface"], "checked": "5a618af0a507"} -->

A pool needs three functions, and so does a body of yours:

1. Include `Water/Types/WaterBodies.h` and derive a struct from `FWaterBody`. Give it an `MSTRUCT`, and an `MPROPERTY(EditAnywhere)` member for each value to edit.

2. `GetPieces` gives the pieces, each with a key made from all that its mesh depends on. If you forget a value, a change of it does not show. The first number here, 2, keeps the key apart from those of the other bodies, and the last bit is set so that a key is never 0.

3. `MakePiece` makes the mesh of one piece. It runs on a worker, so it only reads. Give the texture in meters, with V along the flow.

4. `FindSurface` answers for a point seen from above.

5. Add `Water` to the `Dependencies` of your module.

The build finds it, and it appears in the Body list of the component, and gets its waves, its color and its answers in code from the parts above. See [Water](../Technical/Water.md).

[`Engine/Source/Features/Water/Private/Water/Types/WaterBodies.cpp`](../../Source/Features/Water/Private/Water/Types/WaterBodies.cpp)
