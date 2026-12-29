# Wind

One **Wind** blows over a scene, and **Wind Sources** move the air at some places. They bend the meshes that are soft, and code can ask how the air moves at any place. Near the camera, the wind goes around walls, houses and rocks. A **Plant Pusher** bends plants away from a character. To set it up in the editor, see the [picture guide](../Toolkit/Wind.md).

## Add a wind in code

```cpp
#include "Atmosphere/Components/CWindComponent.h"
#include "World/Components/CTransformComponent.h"

FEntity Wind = GetWorld().CreateEntity("Wind");
Wind.AddComponent<CTransformComponent>().Local.Rotation = FRotator(0.0f, 45.0f, 0.0f).ToQuat();
Wind.AddComponent<CWindComponent>().Speed = 1500.0f;
```

Change its values at any time, for example to let a storm come up.

## Make a blast

```cpp
#include "Atmosphere/Components/CWindSourceComponent.h"

FEntity Blast = GetWorld().CreateEntity("Blast");
Blast.AddComponent<CTransformComponent>().Local.Location = Place;
CWindSourceComponent& Source = Blast.AddComponent<CWindSourceComponent>();
Source.Flow = EWindFlow::Outward;
Source.Speed = 4000.0f;
Source.Radius = 800.0f;
```

Lower its `Speed` over the next half second, then destroy the entity.

## Ask for the wind

```cpp
#include "Atmosphere/Libraries/LWindsLibrary.h"

const FVector Air = LWindsLibrary::GetVelocity(GetWorld(), GetTransform().World.Location);
```

`Air` is how fast the air moves there, in centimeters per second, with the gust that is there now, with every Wind Source that reaches it, and around what is solid. A mesh at the same place bends in the same gust. Use it to push smoke, sails or arrows. Without a wind it is zero.

To ask for many places in one frame, find the wind once:

```cpp
const TOptional<FRenderWind> Wind = LWindsLibrary::Find(GetWorld());
for (FArrow& Arrow : Arrows)
{
    Arrow.Air = LWindsLibrary::GetVelocity(Wind, Arrow.Place);
}
```

## Reference

### Wind component

| Property | Default | Effect |
|---|---|---|
| `Speed` | 500 cm/s | How fast it blows, along the forward arrow of the entity |
| `Gusts` | 0.5 | How much of the speed comes and goes, from 0 to 1 |
| `GustSize` | 2000 cm | How large one gust is. The gusts travel with the wind |

The first active Wind of a scene blows. The log tells you about others, and about one that points straight up or down.

### Wind Source component

| Property | Default | Effect |
|---|---|---|
| `Speed` | 1500 cm/s | How fast the air moves in the middle |
| `Radius` | 500 cm | How far it reaches. The air moves less the farther from the middle |
| `Flow` | `Along` | `Along` the forward arrow, `Outward` from the middle, or `Around` the up arrow |

A view shows the 8 sources that are nearest to its camera. `GetVelocity` counts all of them.

### Plant Pusher component

| Property | Default | Effect |
|---|---|---|
| `Radius` | 70 cm | How far around the entity plants lean away from it |

It moves meshes that have a `Bend` and `HeldAt` at `Ground`. A view shows the 64 pushers that are nearest to its camera, as far away as the settings of the scene say.

### Plants settings

Add these [scene settings](ScenesAndPrefabs.md) as `FPlantSettings`, which the editor calls **Plants**.

| Property | Default | Effect |
|---|---|---|
| `GiveWayWithin` | 1600 cm | How far from the camera plants give way, from 400 to 6400 cm. Beyond 1600 cm the map of what is pushed has four times as many cells, and beyond 3200 cm sixteen times |

### Wind settings

Add these [scene settings](ScenesAndPrefabs.md) as `FWindSettings`, which the editor calls **Wind**.

| Property | Default | Effect |
|---|---|---|
| `bFlowsAroundObstacles` | `true` | The wind goes around colliders near the camera. When it is off, the wind blows through everything |

### Softness of a mesh

The [import settings](Assets.md#change-how-a-file-is-imported) of a mesh have these values in `Wind`, which the editor calls **Softness**. In C++, they are the struct `FWindSway`.

| Property | Default | Effect |
|---|---|---|
| `Bend` | 0 | How many degrees each meter bends in a wind of 500 cm/s. With `HeldAt` at `Top`, how many degrees all of it swings out |
| `HeldAt` | `Ground` | `Ground`: it stands on its origin and bends, more the higher a point is. `Top`: it hangs from its origin and swings as one piece |
| `Swings` | 0.5 | How often it swings in a second |
| `Flutter` | 0 cm | How far its leaves shake in a wind of 500 cm/s: the parts whose material shows both sides or is cut out |

Every part of the mesh bends alike, so a trunk and its leaves stay together. A material on the entity changes nothing of it.

A model can say it for each of its parts, with the custom properties `WindBend`, `WindHeldAt`, `WindSwings` and `WindFlutter` of its materials. They count while the mesh has neither a `Bend` nor a `Flutter` of its own.

## Wind around obstacles

What has a [Collider 3D](Physics3D.md) stops the wind. The air is calm behind a wall, goes around its ends and over its top, and is faster through a gap. Plants, cloth, particles and `GetVelocity` all feel it.

In a [2D scene](Rendering.md#make-the-scene-a-2d-scene), each [Collider 2D](Physics2D.md) stops it in the same way. Seen from the side, the wind goes over a wall and is calm behind it. Seen from above, it goes around.

- It works up to about 25 meters from the camera, and up to 6 meters above the highest obstacle there, at most 16 meters above the ground. Farther away, the wind blows as if nothing stood there.
- An obstacle counts when it is at least about half a meter wide and high. So a wall counts, however thin it is, and a pole does not.
- The lowest collider at each place is the ground. The wind follows its hills, and only a sharp step or a cliff stops it. Past the edge of the ground, the wind blows as if the ground went on.
- Colliders that physics moves, such as crates, do not count. Doors and lifts that code moves do. The wind notices a change within about a second.
- Several views share the air around the first one.
- The editor shows it while the game plays.

## How it works

1. **Air.** The processor keeps a grid of cells around the camera. It holds only how much solid things change the wind, so without any of them it does nothing. Twenty times a second, on a worker thread, the air carries these changes along, stops at the solid cells and finds its balance: as much air goes into each cell as comes out of it. The picture blends from one step to the next.
2. **Forces.** Once in each frame, the GPU finds the wind and the push at each mesh that sways, and how far it can move. All later steps read this.
3. **Bend.** Each corner of a mesh that stands moves along an arc. The arc keeps its length, so grass lies down in a storm and does not get longer. A mesh that hangs turns around its origin.
4. **Gusts.** Smooth noise over the ground, which moves with the wind, says how strong it is at each mesh. All of one mesh feels the same gust.
5. **Pushed aside.** The GPU keeps a map of the ground around each camera. It says which way each spot was pushed, how hard and how high. The map fades, so the plants stand up again. Something soft goes far, and a trunk hardly moves.
6. **Same place everywhere.** The picture, the shadow, the outline of a selected mesh and the smoothing of edges all use the same function. So they stay together.

## See the wind

Four overlays show the wind over your own scene, in the editor and in a game. Turn them on in the **Show** menu, or type a command:

| Command | Shows |
|---|---|
| `show wind.arrows` | Which way the air moves over the ground, and how fast |
| `show wind.gusts` | How fast the air moves, as colors |
| `show wind.sources` | How far each Wind Source reaches, and which way it moves the air |
| `show wind.pushes` | Where something pushes plants aside |

They read the same wind as the plants, on the GPU. The arrows are [debug shapes](Rendering.md#draw-debug-shapes). While the overlays are off they cost nothing. [View Modes](Views.md#wind) explains the colors.

## Cost

A scene without a wind pays nothing. With one, only meshes that sway cost more:

- Their corners take a little longer to place.
- `GPU.SwayForce` finds the forces. It is short, even for a hundred thousand plants.
- Plant Pushers add one small step on the GPU, `GPU.PushPlants`, only while something pushes or plants still stand up.
- With solid things near the camera, the air takes a step twenty times a second. It runs on a worker thread, so the frame does not wait for it. The trace shows it as `Wind.MoveAir`. The game's own thread looks at a small part of the colliders in each step, as `Wind.FindObstacles`. Without solid things only that look is left.
- Their shadows change all the time, so the engine draws them again: a quarter of them in each frame, with simpler triangles. Shadows far from the camera are drawn again less often, because a small movement does not show there.

In a wide meadow, most of the time goes into the shadows of the grass near the camera. To save it, turn off `bCastShadows` for small grass, or lower the `Sharpness` of the [shadows](Shadows.md).

Model each blade and leaf once, and let its material [show both sides](Rendering3D.md#leaves-grass-and-fences).

The scene `Atmosphere/Wilderness` of the project Sandbox has more than a hundred thousand plants over 400 by 400 meters. Use it to measure.

## Limits

- The wind does not move colliders. A tree that leans still collides where it stands upright.
- Wind bends a mesh as one piece. For flags and curtains that fold, use [Cloth](Cloth.md).
- Only colliders stop the wind, and only near the camera. A mesh or a sprite without a collider does not.
- Plants move only on the picture. The push does not reach colliders or code.

## Source

| Type | Responsibility |
|---|---|
| `CWindComponent`, `CWindSourceComponent`, `CPlantPusherComponent` | The properties |
| `LWindsLibrary` | Tells code how the air moves |
| `SAtmosphereSubsystem` | Finds the wind of a scene, moves its gusts, and gives it to the renderer |
| `MAirFlow` | Runs the steps of the air around the camera |
| `MAirGrid` | Moves the air between solid things |
| `LAirObstaclesLibrary` | Finds the ground and what is solid from the colliders |
| `FWindGrid` | What solid things change of the wind, for the renderer and for code |
| `LWindFieldLibrary` | The gusts, and how far and how fast something moves in them |
| `LVulkanWindLibrary` | Gives the wind to the passes, and what it moves to the shadows |
| `Wind.slang` | Bends the corners |
| `PushPlants.slang` | Makes the map of what is pushed aside |
| `LVulkanWindViewLibrary`, `WindView.slang` | Draw the colors of the speed and of what is pushed aside over the scene, and add the arrows to the debug shapes |
| `LWindShapesLibrary` | Draws the Wind Sources |

The components are in `Engine/Source/Features/Atmosphere`. The renderer is in `Engine/Source/Engine/Rendering`.
