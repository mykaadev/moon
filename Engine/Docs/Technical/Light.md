# Inside Light and Exposure

How a scene's light becomes a picture: the values the renderer keeps, what it does each frame, and why. To set up lights and cameras, read [Light in physical units](Rendering3D.md#light-in-physical-units) and the sections after it in Rendering in 3D first; for the frame around them, [Inside the Renderer](Renderer.md); for the sun's shadows, [Inside the Shadows](Shadows.md).

## The data

Light is in physical units all the way through: the sun in lux, the sky in nits, lamps in candela. A pixel's result is its **luminance** in nits, until the tonemapper turns it into a display color.

| Kept by | What |
| --- | --- |
| each view, each frame | its scene constants: the sun's direction and lux times its color, the **sky** and **ground** light in nits, and up to 32 point and spot lights, placed relative to the eye, nearest first |
| each view, from frame to frame | its **exposure**: 16 bytes in GPU memory (exposure value at ISO 100, the exposure, this frame's scale, measured yet). A new view starts at EV 15, a sunny day's |
| each picture size | the **light image**: four 16-bit floats a pixel, the luminance times the exposure, alpha 1 where a mesh drew and 0 where nothing did; and the **bloom chain**, up to 7 images each half the last |

## A frame of light

```text
game thread
FRenderFrames::Build              the sun, the brightest sky light, every point and spot light
MRenderer::Submit                 per view, the lights that reach into it, the 32 nearest   Render.Lights.Visible, .Dropped
FVulkanMeshPass::WriteConstants   scene constants: sun, sky and ground, the lights

GPU
meshes      each pixel: sun (shadowed) + its lights + sky light + its own glow, × last exposure   GPU.Meshes
exposure    1,024 points of the light image → this frame's exposure                               GPU.Exposure
bloom       the light halved down the chain and spread back up                                    GPU.Bloom
tonemap     bloom mixed in, × the new exposure, AgX or PBR Neutral, over the target               GPU.Tonemap
```

A pixel adds up, in nits: the sun's light reflected toward the eye (GGX microfacets, times the shadow), each point and spot light the same way, the sky light from all around, then what the material gives off itself. A scene with no meshes skips everything up to bloom ([A frame](Renderer.md#a-frame)).

## Light stored pre-exposed

The light image holds luminance **times the exposure**, not luminance. The meshes use the exposure the view had at the end of last frame; the exposure step then finds this frame's exposure and writes the ratio of the two, the **scale**, which the tonemapper applies:

```text
stored   = nits × exposure(last frame)
exposure step: exposure(now), scale = exposure(now) / exposure(last frame)
shown    = tonemap(stored × scale) = tonemap(nits × exposure(now))
```

A white surface facing a 100,000-lux sun is about 31,800 nits; at EV 15 the exposure is 1 / (1.2 × 2¹⁵), so the image stores 0.81. A moonless night's 0.001 nits at EV −4 stores 0.013. Either way the stored values sit near 1, far from a half float's limits (full precision down to about 0.00006, and 65,504 at most): a sunlit highlight of millions of nits stores a few hundred.

| Gives | Costs |
| --- | --- |
| a 100,000-lux sun and a 0.001-nit sky in the same 8-byte-a-pixel image, with no clipping and no banding | each frame's light is stored at the last frame's exposure, so only an exposure jump of many stops in one frame (a cut from night into sunlight) could clip or band that frame |

- **See it:** `show probe` gives the light under the mouse in nits and EV, the stored value turned back into nits.

## The sky light

The light from all around is two values per color: the **sky**, the Sky Light's **Luminance** times its **Color**, and the **ground**, the light the ground sends back up:

```text
                sky = Luminance × Color
   ─────────────────────────────────────────────  horizon
                ground = Ground Color × (sun lux × max(sun's height, 0) / π + sky)

   light from a direction d = lerp(ground, sky, 0.5 + 0.5 × d.z)
                            = (sky + ground)/2  +  d.z × (sky − ground)/2
```

That is a mean plus a change along the up axis; the change along the two other axes is zero until the atmosphere fills it. Each value is what a diffuse surface facing straight up (or down) receives, divided by π, so the blend is exact for two even halves.

A pixel reads it twice. Diffuse light reads it along the normal: a floor sees the sky, a ceiling the ground, a wall half of each. Specular light reads it along the mirror direction, bent toward the normal on rough surfaces and with the horizon made sharper by 1 / α (α the roughness squared), so a polished metal shows a crisp horizon and a rough one a blur. The specular share comes from an analytic fit of GGX reflectance over the hemisphere, and both are multiplied by the material's ambient occlusion.

| Gives | Costs |
| --- | --- |
| the sky above, the lit ground below and metals reflecting the horizon for about twenty instructions a pixel, with no image to make or read | nothing shadows it, so a closed room is as bright inside as out; one ground color for the whole scene; two even halves only |

- **See it:** `show probe` on surfaces facing up, down and sideways; the Sandbox's SkyLight golden-image test checks them in nits.

## Point and spot lights

### Each light's reach

A lamp gives `candela / distance²` lux (distance in meters), faded to nothing at its **Range**:

```text
lux = intensity × 10000 / d²  ×  (1 − (d/r)⁴)²  ×  cone²          d, r in cm; d at least 1 cm
cone = saturate((cos(angle from the axis) − cos(outer)) / (cos(inner) − cos(outer)))   1 for a point light
```

With **Range** 0 the light ends where it falls to 1 lux, at 100 × √candela cm (of its brightest color channel): 10 m for 100 cd. The fade keeps most of the inverse square near the light and reaches exactly zero at the range: the same 100 cd lamp gives 4 lux at 5 m without the fade and 3.5 lux with it. A spot's outer cone is clamped to 90°, and its inner cone lies inside the outer one.

A pixel beyond a light's range skips it, and so does one whose surface or triangle faces away from it.

| Gives | Costs |
| --- | --- |
| a light's reach is a closed ball, so culling it is exact; a short range is cheap | not physical near the edge: a light with a short range dims sooner than the inverse square says |

### Culled on the CPU, 32 per view

```text
every light of the frame ──► its reach meets the view? ──► nearest the eye first ──► the first 32 ──► scene constants
  (FRenderFrames)             a ball against 6 planes        ties: the order added     the rest: Render.Lights.Dropped
```

`FLightCulling::Select` runs for each view as the frame is submitted. Each light's reach is the smallest ball around it (`FLightCulling::GetBounds`):

```text
point light            spot, cone wider than 45°           spot, cone narrower than 45°
    .───.                  ╲       ╱   ball around               ╲   ╱   ball through the tip
   (  ●  ) radius r         ╲  ●  ╱    the rim's circle           ╲●╱    and the rim
    '───'                    ╲   ╱                                 ╳
                              tip                                 tip
```

A light whose ball lies wholly outside one of the view's six planes is out. The rest are sorted by squared distance to the eye, and the first 32 (`FLightCulling::MaxLights`) go into the view's scene constants; the order the lights were added breaks ties, so the same lights win every frame. Every lit pixel then walks those 32 or fewer.

| Gives | Costs |
| --- | --- |
| the cost per pixel is bounded by 32 lights; lights out of view cost nothing on the GPU; picking 32 of 1,000 lights takes 0.009 ms, of 10,000 0.07 ms on one core | every lit pixel walks the whole list, near its lights or not: a 1280×720 view lit by 8 lights draws in 0.30–0.32 ms against 0.15–0.16 ms with none, and by 32 in 0.74 ms; past 32, a far light can pop on or off as lights come and go; it allocates and sorts every frame, and lamps inside meshes are gathered again each frame |

- **See it:** `show lights` draws each light's reach, a ball for a point light and the cones of a spot light out to its range. `Render.Lights.Visible` counts the lights the views keep, `Render.Lights.Dropped` those left out past 32. The Sandbox's LocalLights golden-image test checks lamps at 1 m and 2 m, a range that ends and spots inside and outside their cones, in nits.

A light grid per view, each cell listing only the lights that reach it, is planned.

## Exposure

The exposure step is one compute dispatch of 256 threads, after the meshes:

```text
light image                     32 × 32 points, 4 per thread
┌──────────────────┐            · · · · · · · ·   where alpha is 1 (a mesh drew):
│ · · · · · · · ·  │              sum log2(luminance)   (the stored value ÷ the last exposure)
│ · · · ·▓▓▓· · ·  │            · · · · · · · ·   where alpha is 0 (nothing drew): skipped
│ · · · ·▓▓▓· · ·  │
└──────────────────┘            average of the logs ──► target EV ──► EV moves toward it
```

1. **Measure.** Each thread reads four of 1,024 points spread over the image and keeps those a mesh drew; the empty background does not count. The average of the logs is the scene's geometric mean luminance, so one small bright lamp moves it little.
2. **Aim.** The target puts that mean at middle gray (18%): `EV = log2(mean / (1.2 × 0.18))`, clamped between **Minimum** and **Maximum Exposure Value** (−4 and 18). A scene averaging 5,000 nits aims at EV 14.5.
3. **Follow.** The view's EV moves toward the target by `1 − e^(−seconds × Adaptation Speed)` of the way each frame: at the default speed of 1.5, 78% of the way in a second. A view's first frame takes the target at once.
4. **Write.** `exposure = 1 / (1.2 × 2^(EV − Compensation))`, and the scale from last frame's exposure to it.

Without **Automatic**, the step writes the **Exposure Value** as it is (15 by default). Views that show colors as they are (Unlit, Wireframe and the debug colors) skip the step and keep the last exposure, so going back to Lit does not flash.

| Gives | Costs |
| --- | --- |
| no CPU work and no stall: the GPU measures and applies it in the same frame, and nothing is read back | 1,024 points: a small bright thing between them is missed; a view with no meshes does not adapt; the measured average follows the scene smoothly, so after a cut it takes a second or two to settle |

- **See it:** `show exposure` colors each pixel by its stops from middle gray, one color a stop from −5 to +5; `show probe` gives the light under the mouse in nits and EV. The `GPU.Exposure` zone times the step.

## Tonemapping

The tonemapper is drawn into the target, one triangle over the view: it mixes in the bloom, multiplies by the scale, and turns the light into display colors with the camera's **Tonemapper**:

| | AgX (default) | PBR Neutral |
| --- | --- | --- |
| how | pulls colors 20% toward gray, encodes them in a log range of 16.5 stops (−12.47 to +4.03 around middle gray), shapes them with an S curve that puts middle gray at 0.46, gives back 12% saturation | keeps colors as they are up to 0.76, then rolls the brightest channel off toward white, fading saturation as it goes |
| for | scenes: bright saturated light fades to white as on film | products and materials: colors stay true up to the highlights |

The output is premultiplied: where the scene drew, it replaces the target; where nothing drew (alpha 0), only the glow is added, less what black maps to, so the target's own background shows through.

## Bloom

Light spreads around bright light, as in a real lens, through a chain of images each half the size of the last:

```text
light 1920×1080
   │ down: 13 reads in five squares of four (the first step damps single bright pixels)
   ▼
 960×540 ─► 480×270 ─► 240×135 ─► 120×67 ─► 60×33 ─► 30×16 ─► 15×8
    ▲           ▲          ▲          ▲         ▲         ▲        │
    └── + tent ─┴── + tent ┴── ...    up: each level adds a 3×3 tent blur of the one below
tonemap:  light = lerp(light, level 0 ÷ number of levels, Bloom Intensity)
```

Going down, each image is a filtered average of the one above, so every level holds the same light; the first step weights each read by 1 / (1 + its luminance), so one very bright pixel does not flicker as a large blob. Coming back up, each level adds the blurred level below it, so the largest ends up holding them all; the tonemapper divides by their number and moves **Bloom Intensity** of the light toward that glow (0.04 by default). Light is only moved, never added, so only light many stops brighter than its surroundings shows a glow.

The chain stops at 7 levels, or before the smaller side falls under 8 pixels: 7 at 1920×1080, 6 at 1280×720. It is made the first time a picture size draws bloom, and shared by every view of that size. Only the Lit mode with an intensity above 0 draws it.

| Gives | Costs |
| --- | --- |
| wide glows for 0.1 to 0.4 ms; the same look at noon and at night, since it works on exposed light | 7 half-float images per picture size, about a third of the light image's memory (some 5.5 MB at 1920×1080) |

- **See it:** no view yet; set **Bloom Intensity** to 0 to compare. The `GPU.Bloom` zone times the chain.

## Next

[Rendering in 3D](Rendering3D.md) covers the settings. [Inside the Renderer](Renderer.md) shows the frame and the large-world math around the light. [Performance](Performance.md) lists every technique with its numbers.
