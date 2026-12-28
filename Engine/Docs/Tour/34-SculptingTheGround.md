# Sculpting the ground

<!-- route {"id": "terrain", "family": "editor"} -->

*From a stroke of a brush to new ground.*

A brush changes a grid of samples, and a piece such as a river works on top of the result without changing it. The ground is cut into small tiles, and larger chunks are built from them. Each step works only on the parts that changed, so a stroke never builds the whole terrain again.

## [main() of the editor](01-FromSourceToProgram.md#main-of-the-editor)

<!-- stop {"id": "main-ed"} -->

## [RunEditorShell](03-Modules.md#runeditorshell)

<!-- stop {"id": "run-ed"} -->

## [MApplication::Run](02-Startup.md#mapplicationrun)

<!-- stop {"id": "run"} -->

## [RunFrame](02-Startup.md#runframe)

<!-- stop {"id": "frame"} -->

## [UpdateFrame](07-TheEditor.md#updateframe)

<!-- stop {"id": "update"} -->

## [Drawing the panels](07-TheEditor.md#drawing-the-panels)

<!-- stop {"id": "draw-panels"} -->

## [One mouse for everyone](30-ToolsInTheViewport.md#one-mouse-for-everyone)

<!-- stop {"id": "viewtool-share"} -->

## A frame of a stroke

<!-- stop {"id": "terrain-stroke", "file": "Engine/Source/Editor/TerrainEditor/Private/TerrainEditor/TerrainPanel/Libraries/LTerrainStrokesLibrary.cpp", "from": "void LTerrainStrokesLibrary::Continue(", "to": null, "mark": ["ToSculpted(Stroke, Point)", "LTerrainBrushesLibrary::ApplyLine(", "GetSculpts(Editor).Change("], "checked": "41eecb788d01"} -->

While you hold the button, the stroke goes on in each frame from the last place of the mouse to the new one. The stroke keeps the plane where it began, so Flatten has the same target all the way.

The mouse points at the ground that you see, with its pieces. The brush works on the ground below them. ToSculpted takes away the height that the pieces add, so a brush on a hill made by a piece still hits the right samples.

[`Engine/Source/Editor/TerrainEditor/Private/TerrainEditor/TerrainPanel/Libraries/LTerrainStrokesLibrary.cpp`](../../Source/Editor/TerrainEditor/Private/TerrainEditor/TerrainPanel/Libraries/LTerrainStrokesLibrary.cpp)

## The same at any speed

<!-- stop {"id": "terrain-line", "file": "Engine/Source/Features/Terrain/Private/Terrain/Libraries/LTerrainBrushesLibrary.cpp", "from": "void LTerrainBrushesLibrary::ApplyLine(", "to": null, "mark": ["Brush.Radius * StrokeSpacing", "Stamp.Time / LongestTouch", "Touch.Time = ", "Apply(Ground, Brush, Touch, Sculpt)"], "checked": "a17a4a67db5b"} -->

A fast mouse can jump far in one frame. The way is filled with touches that lie at most a quarter of the radius apart, so the stroke has no gaps. A slow frame is also cut into short touches.

The touches share the time of the frame. So the brush moves about the same amount of ground in a second at a high and at a low frame rate. There is a limit to the number of touches, so one huge jump cannot stop the editor.

[`Engine/Source/Features/Terrain/Private/Terrain/Libraries/LTerrainBrushesLibrary.cpp`](../../Source/Features/Terrain/Private/Terrain/Libraries/LTerrainBrushesLibrary.cpp)

## Only the tiles that changed

<!-- stop {"id": "terrain-tiles", "file": "Engine/Source/Features/Terrain/Private/Terrain/Libraries/LTerrainSculptsLibrary.cpp", "from": "void LTerrainSculptsLibrary::Write(", "to": null, "mark": ["TSharedPtr<const FTerrainTile>& Tile", "Moved = Tile->Offsets;", "bChanged = bChanged || Old != Offset;", "Tile = MakeTile("], "checked": "57b5a21ea763"} -->

A sculpt is a list of tiles of 16 by 16 samples. A tile is shared and never changes: to write into one makes a new tile. A tile that nobody touched is empty and takes almost no memory.

So to copy a whole sculpt copies only pointers. The brush, the undo and the workers can each hold a version of the ground at the same time.

Each sample has an offset in three directions, not only a height. So a brush that pushes the way the ground faces can make a cliff that hangs over.

[`Engine/Source/Features/Terrain/Private/Terrain/Libraries/LTerrainSculptsLibrary.cpp`](../../Source/Features/Terrain/Private/Terrain/Libraries/LTerrainSculptsLibrary.cpp)

## Undo of a stroke

<!-- stop {"id": "terrain-undo", "file": "Engine/Source/Editor/TerrainEditor/Private/TerrainEditor/TerrainPanel/Libraries/LTerrainStrokesLibrary.cpp", "from": "void LTerrainStrokesLibrary::End(", "to": null, "mark": ["MakeSetter(Stroke.Before)", "MakeSetter(Stroke.Ground.Sculpt)", "Transactions.AddStep(", "Sculpts->Save(Stroke.Sculpt)"], "checked": "02351d0877e3"} -->

The sculpt is a file, not a part of an entity, so the undo step gets two functions: one that puts the old sculpt back and one that puts the new one back. Both sculpts stay in memory, but they share the tiles that the stroke did not touch.

The file is saved at the end of each stroke, and again after an undo.

[`Engine/Source/Editor/TerrainEditor/Private/TerrainEditor/TerrainPanel/Libraries/LTerrainStrokesLibrary.cpp`](../../Source/Editor/TerrainEditor/Private/TerrainEditor/TerrainPanel/Libraries/LTerrainStrokesLibrary.cpp)

## Placing a piece

<!-- stop {"id": "terrain-piece", "file": "Engine/Source/Editor/TerrainEditor/Private/TerrainEditor/TerrainPieces/Libraries/LTerrainPiecesLibrary.cpp", "from": "TResult<FEntity> LTerrainPiecesLibrary::Place(", "to": "        Desc.Fill(Entity, Spot);", "mark": ["Transactions.Begin(", "Editor.RunCommand(\"entity.create\"", "Entity.AddComponent(Spline);", "Desc.Fill(Entity, Spot);"], "checked": "0b5da1935026"} -->

A piece is an entity with the terrain as its parent, so you can move, copy and delete it as any other. One click makes the entity, turns it down the slope if the piece wants that, and gives it a spline if you draw it along a line.

All of this is one undo step. The command that makes the entity has a step of its own, which becomes a part of this one.

[`Engine/Source/Editor/TerrainEditor/Private/TerrainEditor/TerrainPieces/Libraries/LTerrainPiecesLibrary.cpp`](../../Source/Editor/TerrainEditor/Private/TerrainEditor/TerrainPieces/Libraries/LTerrainPiecesLibrary.cpp)

## Pieces lie on top

<!-- stop {"id": "terrain-above", "file": "Engine/Source/Features/Terrain/Private/Terrain/Objects/MTerrainModifiers.cpp", "from": "    FTerrainSculpt Made = bSame ? *Result : From;", "to": "    Ground.Sculpt = Result;", "mark": ["Made.Tiles[Index] = From.Tiles[Index];", "if (Covered[Index] != 0)", "MakeTile(Ground, From, Work[Index], Made);", "MJobSystem::RunEach("], "checked": "a26163bd4d66"} -->

From is what the brushes made, and it never changes here. The result begins as the last result, and only the tiles that are out of date go back to what the brushes made. Those under a piece are then made again, on workers.

If you move a river, the tiles where it was and the tiles where it is now are out of date. The old bed is gone without any code that fills it.

[`Engine/Source/Features/Terrain/Private/Terrain/Objects/MTerrainModifiers.cpp`](../../Source/Features/Terrain/Private/Terrain/Objects/MTerrainModifiers.cpp)

## Only the chunks that changed

<!-- stop {"id": "terrain-chunks", "file": "Engine/Source/Features/Terrain/Private/Terrain/Subsystems/STerrainSubsystem.cpp", "from": "uint64 STerrainSubsystem::GetChunkKey(", "to": null, "mark": ["LTerrainChunksLibrary::GetChunkRect(", "LTerrainVolumesLibrary::GetKey(", "LTerrainSculptsLibrary::GetKey(Key, *Ground.Sculpt, Rect)"], "checked": "605352171adf"} -->

The mesh of the ground is cut into chunks. Each chunk has a key: a hash of the samples, holes and caves that it is made from. A chunk with the same key as before keeps its mesh, and the others are built again on workers.

So nobody has to say which chunks a change touches. A brush, a piece, an undo and a new height image all end here.

[`Engine/Source/Features/Terrain/Private/Terrain/Subsystems/STerrainSubsystem.cpp`](../../Source/Features/Terrain/Private/Terrain/Subsystems/STerrainSubsystem.cpp)

## Your own piece

<!-- stop {"id": "terrain-own-piece", "file": "Engine/Source/Editor/WaterEditor/Private/WaterEditor/WaterPieces/Libraries/LWaterPiecesLibrary.cpp", "from": "void LWaterPiecesLibrary::RegisterPieces(", "to": "FillRiver, 700.0f", "mark": ["Desc.Width = Width;", "Desc.Fill = Fill;", "Pieces.Register(MoveTemp(Desc));", "Add(\"River\""], "checked": "39a2b3bf29f2"} -->

The terrain editor does not know water. An editor module of its own adds River, Lake, Ocean and Waterfall to the Pieces of the panel with this description. A Width above zero makes a piece that you draw point by point.

For your own button, make an editor module with `"Terrain"` and `"TerrainEditor"` in its Dependencies, and register an FTerrainPieceDesc in MTerrainPieceRegistry from its Register. In Fill, add the components that make the piece. The lake adds a Terrain Modifier for its bed and a Water component. [Terrain](../Technical/Terrain.md#make-a-piece-of-your-own) lists the areas and actions that a modifier can have.

[`Engine/Source/Editor/WaterEditor/Private/WaterEditor/WaterPieces/Libraries/LWaterPiecesLibrary.cpp`](../../Source/Editor/WaterEditor/Private/WaterEditor/WaterPieces/Libraries/LWaterPiecesLibrary.cpp)

## Your own change of the ground

<!-- stop {"id": "terrain-own-action", "file": "Engine/Source/Features/Terrain/Private/Terrain/Modifiers/Types/TerrainActions.cpp", "from": "void FTerrainTerraceAction::Apply(", "to": null, "mark": ["Patch.Num()", "Patch.Points[Index].Z", "* Patch.Shares[Index]"], "checked": "2aca73842dab"} -->

If no action does what you want, write one. This is all of Terrace, which cuts slopes into steps. An action gets a small patch of samples and moves them. Shares says how much the piece works on each sample, and fades out at the edge.

Derive a struct from FTerrainAction, mark its values with MPROPERTY, and register it for that kind with `Kinds.Register<FTerrainAction, FMyAction>("MyAction")`. Do it in the module of your game, not in an editor module, because the game makes the ground too. [A type in the menu](31-EditingAnyValue.md#your-own-type-in-the-menu) shows the call. Apply runs on workers, so it must only read its own values and write the patch. If it looks at the samples around each one, return how many samples far in GetReach, or the tiles do not fit together.

[`Engine/Source/Features/Terrain/Private/Terrain/Modifiers/Types/TerrainActions.cpp`](../../Source/Features/Terrain/Private/Terrain/Modifiers/Types/TerrainActions.cpp)
