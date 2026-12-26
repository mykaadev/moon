# Worlds from a seed

<!-- route {"id": "seed", "family": "content"} -->

*From one number to ground, places and buildings that are the same each time.*

A made world needs no file: one seed gives all of it back. The difficult part is a world that you make in pieces, as the player walks. Then the pieces come in any order, and must still fit. The engine solves this with one rule: where pieces must match, a random number belongs to a place, and never to a turn.

## [main() of the game](02-Startup.md#main-of-the-game)

<!-- stop {"id": "main-game"} -->

## [RunGameProgram](02-Startup.md#rungameprogram)

<!-- stop {"id": "run-game"} -->

## [MApplication::Run](02-Startup.md#mapplicationrun)

<!-- stop {"id": "run"} -->

## [RunFrame](02-Startup.md#runframe)

<!-- stop {"id": "frame"} -->

## [RunFixedSteps](09-OneFrame.md#runfixedsteps)

<!-- stop {"id": "fixed"} -->

## [MWorld::RunStep](09-OneFrame.md#mworldrunstep)

<!-- stop {"id": "run-step"} -->

## [StartNew](04-Behaviors.md#startnew)

<!-- stop {"id": "start-new"} -->

## A random number for a place

<!-- stop {"id": "seed-hash", "file": "Engine/Source/Features/ProceduralContent/Public/ProceduralContent/Noise/Libraries/LSeedLibrary.h", "from": "Value with its bits stirred", "to": 22, "mark": ["uint64 Mix(", "uint64 Combine(uint64 Seed, uint64 Salt)", "uint64 Hash(uint64 Seed, int32 X, int32 Y)"], "checked": "a09426ffcf4a"} -->

The engine makes no world by itself. The code of a game asks for one, often in the `OnStart` of a behavior. All that it asks for begins here. A usual random generator gives a row of numbers, so each result depends on how many came before. These functions have no memory. They stir the bits of what you give them, and the same input gives the same output on every computer. `Combine` makes a new seed for each use, so the trees and the rivers of one world do not follow the same pattern. `Hash` does the same for a place with whole numbers, such as a square of a grid.

[`Engine/Source/Features/ProceduralContent/Public/ProceduralContent/Noise/Libraries/LSeedLibrary.h`](../../Source/Features/ProceduralContent/Public/ProceduralContent/Noise/Libraries/LSeedLibrary.h)

## Noise without a table

<!-- stop {"id": "seed-noise", "file": "Engine/Source/Features/ProceduralContent/Private/ProceduralContent/Noise/Libraries/LNoiseLibrary.cpp", "from": "float LNoiseLibrary::Gradient(uint64 Seed, FVector2 Point)", "to": null, "mark": ["LMathLibrary::Floor(Point.X)", "LSeedLibrary::Hash(Seed, X, Y)", "Fade(FromX)", "LMathLibrary::Lerp(Near, Far"], "checked": "2550e935b419"} -->

Noise is random, but near points have near values, so it looks like hills. The plane is a grid with a slope at each corner, and a hash of the corner selects that slope. Each slope gives a height at the point, and the value blends these four. Nothing is stored and nothing repeats after a number of squares, and any thread can ask for any point. `LNoiseLibrary::Sample` can add several of these fields, each finer and fainter than the last, for ground that is rough from near too. Its values are precise to about a centimeter up to 100 km from the origin.

[`Engine/Source/Features/ProceduralContent/Private/ProceduralContent/Noise/Libraries/LNoiseLibrary.cpp`](../../Source/Features/ProceduralContent/Private/ProceduralContent/Noise/Libraries/LNoiseLibrary.cpp)

## The regions around a player

<!-- stop {"id": "seed-regions", "file": "Engine/Source/Features/ProceduralContent/Private/ProceduralContent/Placement/Libraries/LRegionsLibrary.cpp", "from": "TArray<FRegion> LRegionsLibrary::GetRegionsInRadius(", "to": 25, "mark": ["GetRegionsInBox", "RemoveAll", "StableSort", "LRegionsLibrary::GetSeed"], "checked": "f91798590109"} -->

A world without an end is made in square regions, only near the player. This function gives them, the nearest first, so what the player sees soonest is made soonest. Each region has a seed of its own from its two numbers. So a region that you throw away and make again is the same, from whichever side the player comes.

[`Engine/Source/Features/ProceduralContent/Private/ProceduralContent/Placement/Libraries/LRegionsLibrary.cpp`](../../Source/Features/ProceduralContent/Private/ProceduralContent/Placement/Libraries/LRegionsLibrary.cpp)

## A place for a village

<!-- stop {"id": "seed-site", "file": "Engine/Source/Features/ProceduralContent/Private/ProceduralContent/Placement/Libraries/LPlacementGridLibrary.cpp", "from": "TOptional<FPlacementSite> LPlacementGridLibrary::GetSite(", "to": null, "mark": ["Settings.Salt", "ChanceUse", "Spacing - LMathLibrary::Clamp(Settings.Separation", "Site.Seed"], "checked": "439bffaf5e57"} -->

Villages must be far from each other, but no square may look at its neighbors, as they may not exist yet. The trick is a strip that stays empty. Each square has at most one start, and it lies in the first `Spacing - Separation` of the square. So the next start is always at least `Separation` away, and nobody has to check. Each number for one square comes from the same hash with a different use, so the chance and the place do not depend on each other.

[`Engine/Source/Features/ProceduralContent/Private/ProceduralContent/Placement/Libraries/LPlacementGridLibrary.cpp`](../../Source/Features/ProceduralContent/Private/ProceduralContent/Placement/Libraries/LPlacementGridLibrary.cpp)

## Trees that match at the border

<!-- stop {"id": "seed-scatter", "file": "Engine/Source/Features/ProceduralContent/Private/ProceduralContent/Points/Libraries/LScatterLibrary.cpp", "from": "const float Spread = ", "to": "return Points;", "mark": ["LSeedLibrary::Hash(Seed, Column, Row)", "Offset * Spread", "Location.X >= Max.X", "ApplyDensity"], "checked": "7c40adbf7f0d"} -->

For many things, the same grid has a point in each square, moved a little so that no rows show. The grid is fixed on the world and not on the area you ask for. So two areas that overlap get the same points there, and two areas side by side have no gap and no double tree. A density keeps a share of the points, by a number from the seed of the point itself. `PoissonDisk` spreads points more evenly, but each point depends on the others, so its areas do not match at the border.

[`Engine/Source/Features/ProceduralContent/Private/ProceduralContent/Points/Libraries/LScatterLibrary.cpp`](../../Source/Features/ProceduralContent/Private/ProceduralContent/Points/Libraries/LScatterLibrary.cpp)

## Buildings from pieces

<!-- stop {"id": "seed-assembly", "file": "Engine/Source/Features/ProceduralContent/Private/ProceduralContent/Assembly/Libraries/LAssemblyLibrary.cpp", "from": "// The new piece turns so that its socket faces the open one", "to": 18, "mark": ["SocketYaw + 180.0f - Joining.Yaw", "TurnAboutUp", "IsWithin(Room", "IsFree(Room)", "Accept(Child, Piece)"], "checked": "73295ffa6a88"} -->

A structure starts from one piece and grows at its sockets, which are the places where another piece can join. The new piece turns until its socket faces the open one, and moves until the two meet. Then its box must be free and near enough, and your own function can refuse it, for example where the ground is too steep. If a piece does not fit, the next candidate gets its turn. Here a usual random stream does no harm: a structure is always made as a whole and in one order, so the seed of its place is enough. Pieces turn only around the up axis, and the test uses their boxes, not their shapes.

[`Engine/Source/Features/ProceduralContent/Private/ProceduralContent/Assembly/Libraries/LAssemblyLibrary.cpp`](../../Source/Features/ProceduralContent/Private/ProceduralContent/Assembly/Libraries/LAssemblyLibrary.cpp)

## The same on every core

<!-- stop {"id": "seed-grid", "file": "Engine/Source/Features/ProceduralContent/Public/ProceduralContent/Fields/Types/TGrid2D.h", "from": "void Fill(MJobSystem& Jobs", "to": 13, "mark": ["Jobs.ParallelFor(Height, 4", "Values[ToIndex(X, Y)] = Make(X, Y, GetLocation(X, Y))"], "checked": "416536082368"} -->

A field that you read often goes into a grid once. Here the rule about places pays a second time. No sample needs the one before it, so rows go to all cores in any order, and the grid is the same to the last bit. A test of the engine fills one grid on one thread and one on workers, and compares them. See [Work on all cores](35-WorkOnAllCores.md).

[`Engine/Source/Features/ProceduralContent/Public/ProceduralContent/Fields/Types/TGrid2D.h`](../../Source/Features/ProceduralContent/Public/ProceduralContent/Fields/Types/TGrid2D.h)

## A generator of your own

<!-- stop {"id": "seed-own", "file": "Engine/Source/Features/Terrain/Private/Terrain/Modifiers/Types/TerrainActions.cpp", "from": "void FTerrainNoiseAction::Apply(", "to": null, "mark": ["Patch.Shares[Index]", "LNoiseLibrary::Sample(Noise, 0", "Height"], "checked": "bdabfc70149b"} -->

This is the smallest generator of the engine: the Noise action of a terrain modifier. It shapes the ground patch by patch on the workers, and patches fit, because the height depends only on the place. To add an action like it:

1. Include `Terrain/Modifiers/Types/TerrainActions.h`. Derive a struct from `FTerrainAction`, with `MSTRUCT(DisplayName("Your Name"), Category("Shape"), Tooltip("..."))` and an `MPROPERTY(EditAnywhere)` member for each value to edit.

2. In `void Apply(FTerrainPatch& Patch) const override`, change `Points`, and multiply by `Shares`, which fade out at the edge of the area. Read only the patch and your members, as this runs on several threads.

3. If you look at samples around a point, return how far in `GetReach`.

4. Register it in `Register` of your module: `Registries.GetRegistry<MKindRegistry>().Register<FTerrainAction, FYourAction>("YourName");`. This needs `Core/Modules/Registries/MKindRegistry.h`.

5. Add `Terrain` to the `Dependencies` of the module, and `ProceduralContent` for the noise.

It then appears in the list of actions of the Terrain Modifier. To make the whole ground from code, use `LTerrainFillLibrary`. See [Kinds of values](../Technical/Reflection.md#hold-a-value-of-any-type-of-a-kind), [Terrain](../Technical/Terrain.md) and [Procedural content](../Technical/ProceduralContent.md).

[`Engine/Source/Features/Terrain/Private/Terrain/Modifiers/Types/TerrainActions.cpp`](../../Source/Features/Terrain/Private/Terrain/Modifiers/Types/TerrainActions.cpp)

## A test for a generator

<!-- stop {"id": "seed-own-test", "file": "Engine/Source/Features/ProceduralContent/Tests/PointsTests.cpp", "from": "TEST_CASE(\"A jittered grid gives the same points wherever two areas overlap\")", "to": null, "mark": ["FVector2(0.0f, 0.0f), FVector2(2000.0f, 2000.0f)", "FVector2(1000.0f, 0.0f), FVector2(3000.0f, 2000.0f)", "CHECK(Missing == 0)"], "checked": "51dbb80dab9a"} -->

A generator can be wrong and still look right, until a seam shows somewhere. This test finds that fault. It makes two areas that overlap, and each point in the shared part must be in both. Write one like it for a generator of yours. If it fails, search for a number that depends on an order: a random stream that runs through a loop, or a neighbor that is not there in both areas. See [Testing the engine](38-TestingTheEngine.md).

[`Engine/Source/Features/ProceduralContent/Tests/PointsTests.cpp`](../../Source/Features/ProceduralContent/Tests/PointsTests.cpp)
