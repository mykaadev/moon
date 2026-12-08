# Sandbox

The engine's test bench: a scene for each feature, each pushed hard and measured on its own.

```sh
Sandbox -Open=Shadows/MovingCasters          # start in one scene; Tab opens the scene menu
Sandbox -Offscreen -BenchmarkScenes=5 -Only=Shadows
```

Scenes sit in `Content/Scenes/<Feature>/<Name>/<Name>.scene`. A scene without a camera shows the
game's square, which the arrow keys move; that is the `Input/Square` scene.

## Behaviors

The load lives in the scene, as behaviors:

```toml
[Components.StressGrid]
Mesh = "08021b42-dda3-4325-8dfa-a3a978b69d34"
Count = 2500
Size = 10000.0
Moving = 500

[Components.NameTagLoad]
Tags = 2500
```

| Behavior | Settings |
| --- | --- |
| **Stress Grid** | `Count` copies of `Mesh` in a square of side `Size` ahead of the entity; every other copy shows `AlternateMesh`, and `Accents` copies show `AccentMesh`. `Levels` stacks them `LevelHeight` apart. Each fixed step, `Moving` copies bob a meter, `Churn` copies are destroyed and placed again, and `Swaps` copies change to the next mesh. `Lights` copies have a point light `LightHeight` above (`LightIntensity`, `LightRange`). `Bodies` gives each copy a `Body2D` square of `BodySize` or a `Body3D` shaped by its mesh, sent off at `BodySpeed` |
| **Sound Swarm** | Beside a Stress Grid: `Loops` loops of `LoopSound`, and `Shots` copies each fixed step that play `ShotSound` at their place |
| **Name Tag Load** | Beside a Stress Grid: `Tags` copies, spread over the grid, carry a name tag with a bar that the game draws |
| **Camera Path** | Flies the camera at `Velocity`, only while a benchmark measures |
| **View Tour** | Runs its console `Commands` in turn, `Seconds` apart |
| **Cell Switch** | Shows atlas cell `Cell` on its mesh after `AfterSeconds` |

## Scenes

| Scene | Load |
| --- | --- |
| `Assets/Loading` | One of every model; the bench also runs it from the sources, and times the cook |
| `Assets/MeshSwap` | 600 of 6,000 copies change mesh each step |
| `Audio/SoundSwarm` | 64 loops and 16 short sounds a step |
| `CullingAndLod/CrateField` | 10,000 crates and pillars and 1,000 sphere meshes in a 400 m grid |
| `CullingAndLod/OcclusionWall` | The same field behind a wall |
| `Input/Square` | The square, without a camera |
| `Lights/LocalLights`, `ManyLights`, `SkyLight` | Point and spot lights; 256 lights; the sky light |
| `Materials/Fence`, `MaterialProbes`, `MaterialSample`, `NormalMap` | Cut-outs, material probes, every material image, a normal image |
| `Physics2D/BouncingCrates` | 3,000 crates bumping in a walled square |
| `Physics3D/CrateStacks` | 200 stacks of ten crates toppling |
| `Rendering/LightReference`, `SphereField` | A reference for light; 2,500 dense sphere meshes |
| `Shadows/CellSwitchShadow`, `CutoutShadow`, `MovingCasters` | Kept shadows, cut-out shadows, 2,500 moving casters |
| `TerrainAndScatter/ScatterField` | A 400 m terrain with about 30,000 rocks |
| `UI/NameTags` | 2,500 name tags |
| `Views/ViewTour` | Every debug view in turn |
| `World/Churn` | 500 of 10,000 copies replaced each step |
