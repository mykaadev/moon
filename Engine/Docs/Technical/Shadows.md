# Shadows

In `moon`, the sun casts shadows. The default settings fit a scene the size of a street.
This page shows how to turn shadows on, adjust them to your scene, and fix common problems.

## Turn shadows on

1. Add a Directional Light to the scene. Its `bCastShadows` property is on at the start.
2. Make sure that `bCastShadows` is on for each mesh that must cast a shadow.

Every lit mesh receives shadows.

## Tune shadows

The camera sees shadows up to the `Distance` of the light. This value has the largest effect on quality. A short distance gives sharp shadows, and a long distance gives soft and blocky ones.

1. Select the Directional Light.
2. Set `Shadows.Distance` to the farthest place where the player must see a shadow.
3. Look at a shadow close to the camera. If it is blocky, increase `Shadows.CascadeDistribution` toward 1.
4. If it is still blocky, increase `Shadows.Resolution`.

These values fit a landscape of 1.5 km:

```toml
[Components.DirectionalLight]
Shadows.Distance = 150000.0
Shadows.CascadeDistribution = 0.95
```

## Fix a problem

| Problem | Fix |
|---|---|
| Blocky edges | Decrease `Distance`, or increase `Resolution` |
| Dark stripes on lit surfaces | Increase `DepthBias` by 0.5 |
| Dark stripes on slopes only | Increase `NormalBias` by 0.5 |
| A gap between an object and its shadow | Decrease `DepthBias` and `NormalBias` |
| Shadows stop in the distance | Increase `Distance` |
| Shadows are fully black | Add a Sky Light or a [Sky](Sky.md). See [Light and Exposure](Light.md) |
| A lamp has no shadow | Only the Directional Light casts shadows |
| A very small object has no shadow | Increase `Resolution` or decrease `Distance` |

## Reference

These properties are in the `Shadows` group of a Directional Light:

| Property | Default | Effect |
|---|---|---|
| `Distance` | 20000 cm | How far from the camera shadows reach |
| `CascadeCount` | 4 | How many shadow maps cover that distance, from 1 to 4 |
| `CascadeDistribution` | 0.8 | 0 gives each cascade the same length. 1 gives more detail close to the camera |
| `Resolution` | 2048 | The width of each shadow map, from 256 to 4096 pixels. Double the width uses four times the memory |
| `DepthBias` | 1 | Moves shadows away from the light to remove stripes |
| `NormalBias` | 1.5 | Moves the point that the engine tests away from the surface, to remove stripes on slopes |

The `r.ShadowCache` setting keeps the farthest shadow map between frames. It is on at the start.

## How it works

The engine draws the scene from the direction of the sun into a depth image, the shadow map. A pixel is in shadow when the map has something closer to the sun.

One map cannot be sharp near the camera and also reach the horizon. The engine uses up to four, named cascades. The first covers the area close to the camera, and each of the next ones covers a larger area with less detail. Cascades blend where they meet, and shadows fade out near the end of `Distance`.

Far shadows rarely change. The engine keeps the farthest cascade and divides it into 64 regions. It draws a region again only when a mesh there changes. It draws the meshes that move in each frame, on top of the part that it keeps. When the sun turns or the camera goes far, it draws the whole cascade again.

## Debug

| Command | Shows |
|---|---|
| `show cascades` | Which cascade each pixel uses |
| `show shadow.regions` | Which parts of the farthest cascade the engine drew again |
| `show shadow.volumes` | The area of each cascade, as lines |

[View Modes](Views.md) explains the colors. If you see many red regions in each frame, look for a mesh that your code moves without need.

## Limits

- Point Lights, Spot Lights, and Sky Lights do not cast shadows.
- Only the brightest Directional Light casts shadows.

## Source

| Type | Responsibility |
|---|---|
| `FShadowSettings` | The settings of a light |
| `FVulkanShadows` | Plans and draws the cascades |
| `Shadow.slang` | Draws a mesh into a shadow map |

The renderer is in `Engine/Source/Engine/Rendering`.
