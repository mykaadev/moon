# Light and Exposure

`moon` uses real units for light: the sun is 100,000 lux and a lamp is 100 candela. A camera then sets the exposure, like a real camera.
This page shows how to light a scene and how to control its brightness.

## Light a scene

1. Right-click in the viewport and select **Place Here > Light > Directional Light**. This is the sun.
2. Rotate the light. It shines along its forward axis.
3. Select **Place Here > Light > Sky Light**. It fills the shadows with light from the sky.

For a sky with real colors that lights the scene too, use a [Sky](Sky.md) in place of both.

You do not set the exposure. The camera adjusts it when the scene becomes brighter or darker.

## Common tasks

### Make a sunny day

| Property | Value |
|---|---|
| Directional Light, `Illuminance` | 100000 lux |
| Sky Light, `Luminance` | 5000 nits |

These are the default values.

### Make a night

| Property | Value |
|---|---|
| Directional Light, `Illuminance` | 0.3 lux, for a full moon |
| Sky Light, `Luminance` | 0.001 nits |

Automatic exposure makes even moonlight look bright. To keep the night dark, increase `Exposure.MinimumExposureValue` on the camera, for example to 1.

### Add a lamp

Use a Point Light for a lamp that shines in all directions, and a Spot Light for a cone.

Set `Intensity` in candela. A household bulb is 70 and a street lamp is 2000.

If a lamp has no visible effect in daylight, it is correct: the sun is much brighter than a lamp.

### Make a material shine

Give the material an emissive color in the model file, or set `EmissiveStrength` in a [material of your own](Rendering3D.md#give-a-mesh-another-material). Bloom adds a soft glow around it.

An emissive material does not light the things near it. If you need that, add a Point Light.

### Make the picture brighter or darker

Set `Exposure.Compensation` on the camera. Each step of +1 doubles the brightness, and each step of -1 halves it.

### Lock the brightness

1. Select the camera.
2. Turn off `Exposure.bAutomatic`.
3. Set `Exposure.ExposureValue`.

| `ExposureValue` | Good for |
|---|---|
| 15 | A sunny day |
| 12 | An overcast day |
| 7 | A room with lamps |
| -2 | Moonlight |

A higher value makes the picture darker. To find a good value, type `exposure 12` in the command bar. Type `exposure auto` to go back.

### Choose the look of bright colors

The tonemapper fits a wide range of light into the colors of the screen. Set `Exposure.Tonemapper` on the camera:

- `AgX` lets bright colors fade to white, as film does.
- `PbrNeutral` keeps colors close to their original values.

## Reference

### Directional Light

| Property | Default | Effect |
|---|---|---|
| `Illuminance` | 100000 lux | The brightness |
| `Color` | white | The color |
| `bCastShadows` | true | Casts shadows. See [Shadows](Shadows.md) |

Only the brightest Directional Light in a scene has an effect. In a scene with a [Sky](Sky.md), it is the one on the entity of the Sky. While that sun is down, a [moon](Sky.md#add-stars-and-a-moon) lights the scene.

### Sky Light

| Property | Default | Effect |
|---|---|---|
| `Luminance` | 5000 nits | The brightness of the sky |
| `Color` | `#BBD4FF` | The color of the sky |
| `GroundColor` | `#6C6C6C` | The color of the light that the ground reflects up |

The location of a Sky Light has no effect. Only the brightest one in a scene has an effect, and none in a scene with a [Sky](Sky.md).

### Point Light and Spot Light

| Property | Default | Effect |
|---|---|---|
| `Intensity` | 100 cd | The brightness |
| `Color` | white | The color |
| `Range` | 0 cm | Where the light ends. 0 calculates it from the intensity |
| `InnerConeAngle` | 20° | Spot only: full brightness inside this angle |
| `OuterConeAngle` | 30° | Spot only: no light outside this angle |

The cone angles start at the center of the cone, so 30° makes a cone that is 60° wide.

### Camera

| Property | Default | Effect |
|---|---|---|
| `Exposure.bAutomatic` | true | Adjusts to the brightness of the scene |
| `Exposure.ExposureValue` | 15 | The fixed exposure, when `bAutomatic` is off |
| `Exposure.Compensation` | 0 | Makes the picture brighter or darker, in stops |
| `Exposure.MinimumExposureValue` | -4 | The lowest automatic value |
| `Exposure.MaximumExposureValue` | 18 | The highest automatic value |
| `Exposure.AdaptationSpeed` | 1.5 | How quickly the exposure changes, per second |
| `Exposure.Tonemapper` | `AgX` | How bright colors fit on the screen |
| `BloomIntensity` | 0.04 | The strength of the glow, from 0 to 1 |

## How it works

1. The GPU calculates the light of each pixel, in nits.
2. It measures the average brightness of the meshes in the picture. The background does not count. A [Sky](Sky.md) counts where it is not black.
3. The exposure moves toward the value that makes this average a middle gray.
4. Bloom spreads a small part of the light to the pixels around it.
5. The tonemapper converts the result to screen colors.

Sprites and the UI appear after these steps, so they keep their colors.

## Debug

To compare or turn off lights, open **Window > Debug > Lights**. Each light of the scene is a row there.

| Command | Shows |
|---|---|
| `show lighting` | The light alone, on gray surfaces |
| `show exposure` | Which areas are too bright or too dark |
| `show probe` | The brightness under the mouse, with the `ExposureValue` that fits it |
| `show lights` | The range of each lamp |

[View Modes](Views.md) explains the colors.

| You see | Fix |
|---|---|
| Black shadows | Add a Sky Light or a [Sky](Sky.md) |
| A lamp that does nothing | The sun is too strong next to it. Decrease the `Illuminance` of the sun |
| Brightness that changes when you turn the camera | Bring the minimum and maximum exposure values closer, or lock the exposure |
| A small thing that is too bright against a black background | The background does not count in the average. Set a negative `Compensation` |

## Limits

- Only the sun casts shadows, and at night the moon of a [Sky](Sky.md). Lamps and the light of the sky shine through walls.
- A view shows at most 4096 lamps, and at most 256 reach one place. The nearest ones win. See [Use many lamps](Rendering3D.md#use-many-lamps).
- Light does not bounce from one surface to another.

## Source

| Type | Responsibility |
|---|---|
| `CDirectionalLightComponent`, `CSkyLightComponent`, `CPointLightComponent`, `CSpotLightComponent` | The lights |
| `FExposureSettings` | The exposure settings of a camera |
| `LVulkanPostProcessLibrary` | Exposure, bloom, and tonemapping |
| `Lighting.slang` | The light calculation |

The renderer is in `Engine/Source/Engine/Rendering`.
