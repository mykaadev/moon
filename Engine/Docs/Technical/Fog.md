# Fog and haze

Haze makes distant meshes fade into the sky. Fog lies over your level, and the sun makes beams through it.
This page shows how to add them, change them, and turn them off.

![Tall trunks in fog, with the sun behind them and beams of light between them](Images/Reference-Fog.png)

## Which one to use

| You want | Use | Where |
|---|---|---|
| Hills some kilometers away that fade | Haze | The [Sky](Sky.md). It is on already |
| Mist or fog inside the level | Fog | The Fog component |
| Beams of sunlight | Fog | `bLightShafts` of the Fog. It is on already |

Haze is the air itself, from the ground up to space. It is thin: with a clean sky you see about 200 km. Fog is the weather in your level.

## Add fog

1. In the **Content Browser**, open `Atmosphere/Prefabs`.
2. Drag **Fog** into the viewport.
3. Move it to the height of the ground of your level.
4. Change `Visibility` until you like it.

In C++:

```cpp
#include "Atmosphere/Components/CFogComponent.h"
#include "World/Components/CTransformComponent.h"

FEntity Fog = GetWorld().CreateEntity("Fog");
Fog.AddComponent<CTransformComponent>().Local.Location = FVector(0.0f, 0.0f, 100.0f);
CFogComponent Mist;
Mist.Visibility = 20000.0f;
Mist.Height = 500.0f;
Fog.AddComponent(Mist);
```

Only the height of the entity has an effect. Fog covers the whole level.

## Common tasks

### Make beams of light

1. Add fog with a `Visibility` of about 50 to 100 m.
2. Put objects between the camera and the sun. Beams are the clearest when you look toward the sun.
3. If beams end too early, increase the shadow `Distance` of the Directional Light. Beams use its shadows. See [Shadows](Shadows.md).

### Make low fog in a valley

Put the entity near the bottom of the valley, and give `Height` a small value. Hills then stand out of the fog.

### Put the background of a 2D game in fog

![Rows of pines that fade into fog, with a lamp that glows in it](Images/Fog-2D.png)

A [2D scene](Rendering.md#make-the-scene-a-2d-scene) uses the same component. The distance of a sprite from the plane of the scene says how much fog is in front of it.

1. Drag **Fog** into the scene, and put it at the height of the ground.
2. Move each background away from the plane. In a scene seen from the side, that is `X`: 1000 for near trees, 4000 for far hills.
3. Change `Visibility` until the farthest one is as pale as you like.

- What is on the plane or in front of it stays clear, so the player is always easy to see.
- The 2D lights glow in the fog, and their shadows cut beams out of it. Turn off `bLightShafts` for fog with an even light.
- In a scene seen from above, the fog lies on the ground. Sprites below the entity are deep in it, and sprites high above it stand out.
- Grids of tiles and effects are in the fog too.
- The background color of the scene gets no fog. Use a sprite for the sky.

### Make the distance hazier

Increase `Haze` of the Sky. This also changes the sky.

| `Haze` | You see about |
|---|---|
| 1 | 200 km |
| 10 | 65 km |
| 50 | 15 km |

For a shorter distance, use a Fog with a large `Height`.

### Turn them off

| You want | Do this |
|---|---|
| No haze on meshes | Turn off `bFadeDistance` of the Sky |
| No fog | Deactivate or delete the entity |
| Fog without beams | Turn off `bLightShafts` of the Fog |

What is off has no cost.

## Reference

### Fog

| Property | Default | Effect |
|---|---|---|
| `Visibility` | 100000 cm | How far you can see where the fog is thickest. At this distance, 2 % of the contrast is left |
| `Height` | 1000 cm | How fast the fog becomes thinner above the entity. At this height, a third is left. Below the entity, all fog is equally thick |
| `Color` | White | The color of the light that the fog sends on. Use gray for smoke and brown for dust |
| `bLightShafts` | On | The shadows of the sun cut beams out of the fog. When it is off, the fog glows around the sun only in front of the sky and distant objects |

The light of the fog is not a property. It follows from the sun and the sky, so fog is orange at sunset and dark at night. In a scene without a Sky, it follows from the Directional Light and the Sky Light.

Only one fog in a scene has an effect: the one with the shortest `Visibility`. The log tells you about others.

## How it works

Haze and fog are added in one step, after the meshes and the sky.

1. **Amount.** How much haze and fog is between the camera and a pixel has an exact formula. There are no steps or bands at any distance.
2. **Haze.** A mesh gets a part of the light of the sky behind it. The part grows with the distance, until the mesh has the color of the sky.
3. **Fog.** The fog sends on the light of the sun, mostly forward, and the mean light of the sky.
4. **Beams.** In an image of half the size, the engine looks at 24 points along the way to each pixel. It asks the shadow map if the sun shines there. It uses the pages that the picture needs, and coarser ones between them. It smooths the result, and takes the part in shadow away from the fog.

No step uses older frames, so a moving camera leaves no trails.

In a 2D scene, there is no such step. Each sprite, grid of tiles and effect mixes the fog into its own color while it is drawn. The picture of the 2D lights gives the light of the fog.

### Cost

Beams cost the most. Fog without beams costs much less, and haze alone the least. The cost grows with the number of pixels.

Beams also need about 4 MB of GPU memory for each view at 1080p.

## Debug

The cost is in the zones `GPU.Fog` and `GPU.LightShafts`. `GPU.Fog` contains the other one. See [Profiling](Profiling.md).

| You see | Fix |
|---|---|
| No fog | Give the entity a Transform. Check that `Visibility` is not much larger than your level |
| No beams | Turn on the shadows of the Directional Light |
| Beams end in the distance | Increase the shadow `Distance` of the Directional Light |
| Fog on top of hills too | Make `Height` smaller, or move the entity down |
| No fog in a view of a 3D scene from the top or the side | Such a view has no distance. This is intended |
| No fog on a sprite of a 2D scene | Move the sprite away from the plane, to the far side of it |

## Limits

- In a 3D scene, beams come only from the sun, or from the moon at night. Point lights and spot lights light meshes in the fog, but not the fog.
- Fog has one thickness over the whole level. It has no shapes, and it does not move with the wind. For shapes in the sky, use [Clouds](Clouds.md).
- The edges of beams are soft, about 8 pixels wide. Objects thinner than that make weak beams.
- The light of the sky reaches fog everywhere, also inside a closed room.
- Fog does not make the light on the ground weaker.

## Source

| Type | Responsibility |
|---|---|
| `CFogComponent` | The properties |
| `SAtmosphereSubsystem` | Finds the fog of a scene and gives it to the renderer |
| `LVulkanFogLibrary` | Draws haze, fog and beams |
| `FFlatFog` | How much fog is in front of a sprite of a 2D scene |
| `Fog.slang`, `FlatFog.slang` | The formulas, for 3D and 2D scenes |

The component is in `Engine/Source/Features/Atmosphere`. The renderer is in `Engine/Source/Engine/Rendering`.
