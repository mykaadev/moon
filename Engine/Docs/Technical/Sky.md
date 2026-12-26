# Sky

A Sky gives a scene the colors of a real sky, at each time of day and from the ground up to space. It also lights the scene.
This page shows how to add a sky, change it, and turn it off.

![Four shapes on a floor at sunset, with long shadows and clouds that glow orange](Images/Reference-Sky.png)

## Add a sky

1. Delete the Directional Light and the Sky Light of the scene. The sky replaces both.
2. In the **Content Browser**, open `Atmosphere/Prefabs`.
3. Drag **Sky** into the viewport.

A new project from the 3D template has a sky already. If your game has C++ code and the folder is not there, add `"Atmosphere"` to the `Dependencies` of your game module. See [Modules](Modules.md).

In C++, put a Sky and a Directional Light on one entity. The light is the sun:

```cpp
#include "Atmosphere/Components/CSkyComponent.h"
#include "World/Components/CDirectionalLightComponent.h"
#include "World/Components/CTransformComponent.h"

FEntity Sky = GetWorld().CreateEntity("Sky");
Sky.AddComponent<CTransformComponent>();
Sky.AddComponent<CDirectionalLightComponent>();
Sky.AddComponent<CSkyComponent>();
```

## Common tasks

### Change the time of day

Rotate the Sky entity. The colors of the sky, the sun and the shadows follow.

| The sun is | You see |
|---|---|
| High | A deep blue sky that becomes pale near the horizon |
| 2 degrees above the horizon | A sunset |
| 6 degrees below the horizon | The last light of the day |

To move the sun while the game runs, rotate the entity in a behavior. Nothing has to be calculated before.

### See the planet

Set `bShowGround` for a view from high up or from space. You then see the ground of the planet, with its curve.

The ground is at the height of the Sky entity. Move the entity to the height of the sea or the ground of your level.

### Add stars and a moon

1. In the **Content Browser**, open `Atmosphere/Prefabs`.
2. Drag **Stars** and **Moon** into a scene that has a sky.

![A rocket by moonlight, with a half moon, stars and the Milky Way behind the clouds](Images/Reference-Night.png)

The stars come out when the sky gets dark. From high up and from space you also see them by day.

Rotate the Stars entity to turn all the stars. Its up arrow points at the pole star.

Rotate the Moon entity to move the moon. Its light travels along the forward arrow, the same as the light of the sun. The sun lights the moon, so its phase follows from where both are:

| The moon is | You see |
|---|---|
| Opposite the sun | A full moon |
| At a right angle to the sun | A half moon |
| Near the sun | A thin crescent |

While the sun is down, the moon lights the scene. A full moon gives 0.3 lux, and a half moon about a tenth of that. The camera needs some seconds to get used to the dark, as eyes do.

### Add clouds

Drag **Clouds** from `Atmosphere/Prefabs` into the scene. See [Clouds](Clouds.md).

### Turn the sky off

| You want | Do this |
|---|---|
| The sun alone, with a flat background | Remove the Sky component. Add a Sky Light for the shadows |
| No sky and no sun | Deactivate the entity |
| No sky in the whole game | Remove `"Atmosphere"` from the `Dependencies` of your game module |

The color behind the scene is then `Background` in the **World Settings**. A scene without a sky has no cost for it.

## Reference

### Sky

| Property | Default | Effect |
|---|---|---|
| `AirDensity` | 1 | How much air there is, compared to the Earth. More air gives a redder sunset |
| `Haze` | 1 | How much dust and water is in the air. 1 is very clean air. More makes the sky near the sun white, the rest of the horizon gray, and distant meshes fade earlier |
| `GroundColor` | `#6C6C6C` | The color of the light that the ground reflects up, and of the ground with `bShowGround` |
| `bShowGround` | Off | Draws the ground of the planet below the horizon. Without it, the sky continues down behind your level |
| `bFadeDistance` | On | Distant meshes fade into the color of the sky behind them. See [Fog and haze](Fog.md) |

The `Illuminance` and the `Color` of the Directional Light are the light of the sun on the ground at noon, without clouds. The sky makes it weaker and redder when the sun is low.

### Stars

| Property | Default | Effect |
|---|---|---|
| `Brightness` | 1 | How bright the stars are |
| `MilkyWay` | 1 | How bright the Milky Way is. 0 for none |

### Moon

| Property | Default | Effect |
|---|---|---|
| `Size` | 2 | How large the moon looks, compared to the real one. It does not change its light |
| `Illuminance` | 0.3 | The light of a full moon on the ground, in lux |
| `Color` | `#D6E2FF` | The color of the moon and its light |

The shadows of the moon use the shadow settings of the Directional Light of the sky.

### More than one

Only one sky in a scene has an effect: the one with the brightest sun. A Sky Light has no effect in a scene with a sky. The log tells you about both.

## How it works

The sky is calculated from the way that air scatters sunlight, with the measured values of the air of the Earth. It is not a picture.

1. Three small images keep how the air changes light. They are made again only when the properties of the Sky change.
2. One small image keeps the sky and the ground around the camera. It is made in each frame.
3. The light of the scene is the sum of this image: one color for surfaces that face up, and one for surfaces that face down.
4. The sky is drawn after the meshes, only where no mesh is. The moon and the Milky Way are part of it.
5. The stars are drawn over the sky, one small dot each: the 282 real ones that make the constellations, and 5200 dim ones that the engine makes up.

The method is from Sebastien Hillaire, "A Scalable and Production Ready Sky and Atmosphere Rendering Technique" (2020).

### How accurate it is

These parts follow the physics: the colors, the brightness in real units, the curve and the position of the horizon, and the shadow of the planet after sunset.

These parts are simplified:

- Light that scatters more than once is estimated, not followed. The estimate is worst in thick haze.
- Light has three colors, not a full spectrum.
- Air does not bend light. In reality this lifts a setting sun by about its own width.
- All haze is of one type. It sends 70 % of its light mostly forward, and 30 % evenly to all sides.
- The disk of the sun has the correct size, but its brightness has a limit, because a screen cannot show the real one.
- A camera below 5 m sees the sky as from 5 m. This moves the horizon by about half a pixel in a 1080p picture.
- Without `bShowGround`, the sky continues below the horizon, where a real planet has ground.
- The ground is a smooth ball of one color.
- Stars and the Milky Way are brighter than the real ones, compared to the rest of the picture. A screen cannot show the real ones.
- At night the air glows evenly. In reality it is brighter around the moon.

## Debug

| Command | Shows |
|---|---|
| `show lighting` | The light of the sun and the sky on gray surfaces |
| `show probe` | The brightness of the sky under the mouse |

The cost is in the zones `GPU.SkyTables`, `GPU.SkyLight`, `GPU.Sky` and `GPU.Stars`. See [Profiling](Profiling.md).

| You see | Fix |
|---|---|
| No sky, and a message in the log | Add a Directional Light to the Sky entity |
| No stars or moon, and a message in the log | Add a [sky](#add-a-sky) to the scene |
| No stars at night | The sun is less than about 10 degrees below the horizon. Rotate the Sky entity further |
| A flat band between the end of your level and the horizon | It is the ground of the planet. Turn `bShowGround` off |
| No sky in a view from the top or the side | Such a view has no horizon. The scene still gets the light |

## Limits

- A scene has one atmosphere, with the size and the air of the Earth. Scenes can each have their own.
- A scene has one moon, and nothing moves by itself. Rotate the entities in a behavior.
- The sky does not appear in reflections, and meshes do not block its light.

## Source

| Type | Responsibility |
|---|---|
| `CSkyComponent`, `CStarsComponent`, `CMoonComponent` | The properties |
| `SAtmosphereSubsystem` | Finds the sky of a scene and gives it to the renderer |
| `LVulkanSkyLibrary` | Makes the images, the light and the picture |
| `LVulkanNightLibrary` | Draws the stars and the Milky Way |
| `LStarCatalogLibrary` | Where the stars are, and how bright |
| `Atmosphere.slang` | The air |

The component is in `Engine/Source/Features/Atmosphere`. The renderer is in `Engine/Source/Engine/Rendering`.
