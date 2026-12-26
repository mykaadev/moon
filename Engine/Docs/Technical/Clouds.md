# Clouds

Clouds give a scene one layer of white heaps over the whole planet. You can look up at them, fly through them, and see them from space. They throw soft shadows on your level.
This page shows how to add them, change them, and turn them off.

![A sea of clouds from above, with the low sun over the horizon](Images/Reference-Clouds.png)

## Add clouds

You need a [Sky](Sky.md) in the scene. It gives the clouds their light.

1. In the **Content Browser**, open `Atmosphere/Prefabs`.
2. Drag **Clouds** into the viewport.

In C++:

```cpp
#include "Atmosphere/Components/CCloudsComponent.h"
#include "World/Components/CTransformComponent.h"

FEntity Clouds = GetWorld().CreateEntity("Clouds");
Clouds.AddComponent<CTransformComponent>();
CCloudsComponent Layer;
Layer.Coverage = 0.6f;
Clouds.AddComponent(Layer);
```

The entity marks the height of the ground. The clouds cover the whole sky, wherever you put it.

## Common tasks

### Change the weather

| You want | `Coverage` | `Density` |
|---|---|---|
| A few small clouds | 0.2 | 1 |
| A nice day | 0.4 | 1 |
| A gray day | 0.9 | 1 |
| A storm | 1 | 3 |

### Move the clouds

The clouds move in the game, and stand still in the editor. Rotate the entity to choose the direction: they move along its forward arrow. `Wind` is their speed.

### Make them faster

Set `r.FastClouds` to `true`. The engine then takes fewer steps through the clouds. They cost much less, and their edges look a little rougher. See [Settings and Console](SettingsAndConsole.md).

### Turn them off

| You want | Do this |
|---|---|
| No clouds | Deactivate or delete the entity |
| Clouds without shadows | Turn off `bCastShadows` |

What is off has no cost.

## Reference

| Property | Default | Effect |
|---|---|---|
| `Coverage` | 0.4 | How much of the sky is covered. 0 is clear, and 1 is closed |
| `Height` | 150000 cm | From the entity up to the flat bottoms of the clouds |
| `Thickness` | 150000 cm | From the bottoms up to the tops of the tallest clouds |
| `Density` | 1 | How thick the clouds are. Less is a thin veil, and more is darker below |
| `Size` | 1 | How large each cloud is |
| `Wind` | 1000 cm/s | How fast the clouds move |
| `bCastShadows` | On | The clouds take sunlight or moonlight from your level |

Only one entity with clouds in a scene has an effect. The log tells you about others.

## How it works

1. **Shape.** Three images keep where there are clouds, how round they are, and how their edges look. The GPU makes them once.
2. **Way.** In an image of half the size, the engine follows the way through each pixel. Its steps are short inside clouds and longer in clear air. Each step looks toward the sun to find how much light arrives.
3. **Picture.** The clouds go over the picture together with the fog, so haze also covers distant clouds.
4. **Shadow.** One image, 20 km wide around the camera, keeps how much light comes through the layer. Farther away, all of the level gets the mean light.

No step uses older frames, so a fast camera leaves no trails.

### Cost

Clouds cost the most when the camera is inside one. The cost grows with the number of pixels. Clouds also make the zone `GPU.Fog` a little longer.

## Debug

The cost is in the zones `GPU.Clouds` and `GPU.CloudShadow`. See [Profiling](Profiling.md).

| You see | Fix |
|---|---|
| No clouds, and a message in the log | Add a [Sky](Sky.md) to the scene |
| No clouds, and no message | `Coverage` is 0, or the view is from the top or the side. Such a view has no sky |
| Clouds cut through mountains | Increase `Height` |
| No shadows on the ground | `Coverage` is low, and the sun shines through a gap. Or the sun is low: then all of the level gets the mean light |

## Limits

- There is one layer, with one kind of cloud. There is no rain and no lightning.
- Shadows fall on meshes and on fog, but not on the ground of the planet that `bShowGround` draws.
- Beams of light from gaps in the clouds need [fog](Fog.md).
- Under a closed layer, the light from the sky stays as blue as on a clear day.

## Source

| Type | Responsibility |
|---|---|
| `CCloudsComponent` | The properties |
| `SAtmosphereSubsystem` | Finds the clouds of a scene, moves them, and gives them to the renderer |
| `LVulkanCloudsLibrary` | Makes the images and follows the ways |
| `Clouds.slang` | Where there is cloud, and its shadow |

The component is in `Engine/Source/Features/Atmosphere`. The renderer is in `Engine/Source/Engine/Rendering`.
