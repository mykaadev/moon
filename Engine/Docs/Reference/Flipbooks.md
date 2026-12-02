# Flipbooks

A flipbook shows the frames of a sprite sheet, an image with many pictures in a grid, one after another at a rate: a flickering flame, a walking character, an explosion. A `.flipbook` file describes it, a `Flipbook` component plays it on an entity's sprite, and the `MFlipbooks` subsystem of every game world sets the sprite's frame each frame.

```toml
# Content/Sprites/Flame.flipbook
[Flipbook]
Texture = "4fed83b2-901b-4cd0-9088-8c6d2f76e4c6"   # the sheet
FrameSize = [64.0, 64.0]                           # each frame, in pixels
Columns = 4                                        # frames in a row of the sheet
FirstFrame = 0                                     # where it starts on the sheet, counted from 0
FrameCount = 4
FramesPerSecond = 18.0
bLoop = true                                       # false stays on the last frame
```

Frames are read left to right, top to bottom. On an entity with a Sprite, the Flipbook component's `Flipbook` names the asset; `Speed` scales its rate, `bPlaying` holds the frame when off, and `Time` (not saved) is how long it has played. Each frame the subsystem gives the sprite the flipbook's sheet and the frame's region.

## How it works

```
each frame (Late):  Time += DeltaTime × Speed            (only while bPlaying)
                    frame = ⌊Time × FramesPerSecond⌋      (wrapped when bLoop, else held on the last)
                    cell  = FirstFrame + frame:  column = cell % Columns, row = cell / Columns
                    sprite.Texture = the sheet,  sprite.Region = that cell
```

The frame comes from `Time` alone, so the component holds no other state: a flipbook copied, saved or restarted shows the same frame for the same time.

| Gives | Costs |
| --- | --- |
| one texture for every frame, so a hundred flames draw from one sheet | every frame has the same size and lasts as long as the others |
| a flipbook is data: change the file and the playing ones follow | the sprite's texture and region belong to the flipbook while it plays; set them by hand only on a sprite without one |
| frames follow game time: pausing or slowing the world pauses or slows them | it runs in the `Late` group, after gameplay: a flipbook that gameplay starts shows its first frame in the same frame |

## Sprite regions

A sprite shows part of its texture when its `RegionSize` is above zero: the rectangle at `RegionPosition`, in the texture's pixels from its top left. The world renderer and the editor's viewport draw regions; a flipbook writes them, and they can be set by hand for a single picture of a sheet.

## In code

| Type | Module | Header |
| --- | --- | --- |
| `FFlipbook` | Engine | `Flipbooks/Data/FFlipbook.h`: the file's values, reflected |
| `FFlipbookComponent` | Engine | `Flipbooks/Components/FlipbookComponents.h` |
| `FFlipbooks` | Engine | `Flipbooks/Library/FFlipbooks.h`: the frame due at a time, a frame's place on the sheet, reading a file |
| `MFlipbooks` | Engine | `Flipbooks/MFlipbooks.h`: the subsystem, in the `Late` group |

`Application.GetAssets().FindFlipbook(Id)` reads a flipbook once and keeps it until its file changes. Flipbooks play in game time, so they pause with the world. Moon Miner's ship flame is one, on the `Flame` prefab.

## What comes next

The FlipbookEditor board's editor; frames with their own durations; events on frames; playing in the editor's edit world, which shows a sprite as it was authored.
