# Wind

One **Wind** blows over a scene. It bends the meshes whose material sways, and code can ask how the air moves at any place. To set it up in the editor, see the [picture guide](../Toolkit/Wind.md).

## Add a wind in code

```cpp
#include "Atmosphere/Components/CWindComponent.h"
#include "World/Components/CTransformComponent.h"

FEntity Wind = GetWorld().CreateEntity("Wind");
Wind.AddComponent<CTransformComponent>().Local.Rotation = FRotator(0.0f, 45.0f, 0.0f).ToQuat();
Wind.AddComponent<CWindComponent>().Speed = 1500.0f;
```

Change its values at any time, for example to let a storm come up.

## Ask for the wind

```cpp
#include "Atmosphere/Libraries/LWindsLibrary.h"

const FVector Air = LWindsLibrary::GetVelocity(GetWorld(), GetTransform().World.Location);
```

`Air` is how fast the air moves there, in centimeters per second, with the gust that is there now. A mesh at the same place bends in the same gust. Use it to push smoke, sails or arrows. Without a wind it is zero.

## Reference

### Wind component

| Property | Default | Effect |
|---|---|---|
| `Speed` | 500 cm/s | How fast it blows, along the forward arrow of the entity |
| `Gusts` | 0.5 | How much of the speed comes and goes, from 0 to 1 |
| `GustSize` | 2000 cm | How large one gust is. The gusts travel with the wind |

The first active Wind of a scene blows. The log tells you about others, and about one that points straight up or down.

### Material

A [material](Rendering3D.md#material-file) has these values in `Wind`. In C++, they are the struct `FWindSway`.

| Property | Default | Effect |
|---|---|---|
| `Bend` | 0 | How many degrees each meter bends in a wind of 500 cm/s. With `HeldAt` at `Top`, how many degrees all of it swings out |
| `HeldAt` | `Ground` | `Ground`: it stands on its origin and bends, more the higher a point is. `Top`: it hangs from its origin and swings as one piece |
| `Swings` | 0.5 | How often it swings in a second |
| `Flutter` | 0 cm | How far its parts shake in a wind of 500 cm/s |

The materials of a model take the same values from the custom properties `WindBend`, `WindHeldAt`, `WindSwings` and `WindFlutter`.

## How it works

1. **Bend.** Each corner of a mesh that stands moves along an arc. The arc keeps its length, so grass lies down in a storm and does not get longer. A mesh that hangs turns around its origin.
2. **Gusts.** Smooth noise over the ground, which moves with the wind, says how strong it is at each mesh. All of one mesh feels the same gust.
3. **Same place everywhere.** The picture, the shadow, the outline of a selected mesh and the smoothing of edges all use the same function. So they stay together.

## Cost

A scene without a wind pays nothing. With one, only meshes that sway cost more:

- Their corners take a little longer to place.
- Their shadows change all the time, so the engine draws them again. Shadows far from the camera are drawn again less often, because a small movement does not show there.

To save time, turn off `bCastShadows` for small grass.

## Limits

- The wind does not move colliders. A tree that leans still collides where it stands upright.
- Wind bends a mesh as one piece. For flags and curtains that fold, use [Cloth](Cloth.md).
- Meshes do not shield each other from the wind.

## Source

| Type | Responsibility |
|---|---|
| `CWindComponent` | The properties |
| `LWindsLibrary` | Tells code how the air moves |
| `SAtmosphereSubsystem` | Finds the wind of a scene, moves its gusts, and gives it to the renderer |
| `LWindFieldLibrary` | The gusts, and how far and how fast something moves in them |
| `LVulkanWindLibrary` | Gives the wind to the passes, and what it moves to the shadows |
| `Wind.slang` | Bends the corners |

The component is in `Engine/Source/Features/Atmosphere`. The renderer is in `Engine/Source/Engine/Rendering`.
