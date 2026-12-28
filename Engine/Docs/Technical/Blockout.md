# Blockout

Blockout mode builds the first version of a level: rooms, walls, ramps and stairs that you draw in the viewport. The result is a mesh that you can walk on at once, and that you can change for as long as you like.

For ready-made parts, such as a pillar that you only place, see [basic shapes](Gameplay.md#basic-shapes).

## Draw a room

1. In the viewport, click the button with the cube. This starts Blockout mode, and its panel opens on the left. You can also press `Alt 3`.
2. Click **Box**.
3. Drag over the ground for what the box covers. Then move the mouse up for the height, and click.
4. Click **Cut**, and draw a box on a wall. Push it in, and click. This is a door.

Everything keeps to the **Grid**, which is 50 centimeters at first. `0` turns it off, and `Ctrl` leaves it while you draw. A shape draws on any face of a blockout mesh, such as a wall. On other things it lies flat.

| Shape | What you get |
| --- | --- |
| **Box** | Walls, floors, steps and crates |
| **Ramp** | A slope that rises the way you draw it |
| **Stairs** | Steps of the height that you set |
| **Cylinder** | A pillar, round or with a few sides |
| **Cone** | A cone, or a pyramid with 4 sides |
| **Arch** | A wall with a round opening |
| **Outline** | Any flat shape. Click each corner, then the first one again |

| Result | What becomes of the shape |
| --- | --- |
| **New** | It is an entity of its own |
| **Join** | It becomes part of the mesh that you draw it on, or else of the selected mesh. With neither, it is an entity of its own |
| **Cut** | It cuts a hole in each mesh that it reaches into |

`Esc` stops. `Ctrl Z` takes back each step.

## Change a shape

Select what you want to move, in the row under **Change**: **Object** for a whole mesh, **Faces**, **Edges** or **Points**. Then drag it.

| To | Do this |
| --- | --- |
| Pull a wall | Select **Faces** and drag the wall |
| Add a part that sticks out | Hold `Shift` and drag a face |
| Select more | Hold `Ctrl` and click |
| Move an edge or a point up | Hold `Shift` and drag it |
| Put a frame inside a face, such as for a window | Select the face and click **Inset** |
| Cut a mesh in two halves that move apart | Click **Slice**, and click a side |
| Leave a hole | Select a face and press `Del` |
| Make a room of a box | Click **Turn Inside Out** |
| Give one wall another color | Select it, choose a **Material** and click **Set Material** |
| Make one mesh of several | Select them and click **Join Selected** |

## Make a shape of your own

A shape is a type that comes from `FBlockoutForm`. Put it in a header:

```cpp
#include "Blockout/Types/BlockoutForms.h"

// A block with one corner cut off
struct MSTRUCT(DisplayName("Wedge"), Tooltip("A block with one corner cut off")) FWedge final : public FBlockoutForm
{
    FBlockoutSolid Make(const FVector& Size) const override;

    FUIIcon GetIcon() const override { return "Garden.Wedge"; }
};
```

Then register it in `Register` of your [module](Modules.md):

```cpp
#include "Core/Modules/Registries/MKindRegistry.h"

Registries.GetRegistry<MKindRegistry>().Register<FBlockoutForm, FWedge>("Wedge");
```

The shape is now in the panel, with its properties below the buttons.

`GetIcon` gives the picture on its button, here `Resources/Icons/Wedge.png` in the module `Garden`. See [icons](ToolUI.md#icons). `LBlockoutSolidsLibrary` has functions to make and to change a solid, also in a game while it runs.

## Reference

### Blockout Mesh

| Property | Default | Meaning |
| --- | --- | --- |
| `Solid` | empty | Its points and faces |
| `Material` | empty | The material of faces without one of their own |
| `bCollides` | `true` | Off lets everything pass through it |
| `Friction` | `0.6` | The grip of its surface. `0` is ice |
| `bCastShadows` | `true` | Whether it casts shadows |

### Commands

| Command | What it does |
| --- | --- |
| `mode.blockout` | Starts Blockout mode |
| `blockout.draw Box` | Starts to draw a shape. `--result` is `New`, `Join` or `Cut`, and `--grid` sets the grid |
| `blockout.add Box` | Adds a shape without the mouse. Inputs: `--size`, `--at`, `--turn`, `--join` and `--cut` |
| `blockout.extrude`, `blockout.inset`, `blockout.deleteFaces` | Change the selected faces, or those that `--facing 0,0,1` picks |
| `blockout.setMaterial`, `blockout.turnInsideOut` | Change a mesh |
| `blockout.combine` | Joins the selected meshes, or with `--cut` cuts the others out of the last one |

## Limits

- **Join** and **Cut** need closed meshes. A mesh with a hole from `Del` cannot cut.
- **Inset** needs faces that lie flat beside each other.

## Source

The meshes are in the module `Blockout`, in `Engine/Source/Features/Blockout`. The mode is in `Engine/Source/Editor/BlockoutEditor`.
