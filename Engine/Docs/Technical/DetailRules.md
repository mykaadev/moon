# Detail Rules

**Detail rules** say how much detail one kind of thing needs: how far a mesh may stray from its full shape, how small it may get before it is left out, and how soon its shadow follows it. Culling, [Selene](Selene.md) and [shadows](Shadows.md) read these rules. They know nothing about plants, characters or coins themselves, so your game can add a kind of its own or change one of the engine.

The engine has two sets of rules:

| Rules | For | What is different |
| --- | --- | --- |
| `Default` | Everything that no others are for | - |
| `Foliage` | Meshes that [sway in the wind](Wind.md) | While there is a wind, the shadow may stray twice as far. It moves, so nobody sees it |

You do not have to do anything to use them. Each mesh gets the rules that fit it.

## Choose the rules of one object

1. Select the object in the editor.
2. Click **Add Component** and select **Detail Rules**.
3. Choose the rules in **Rules**. The list has those of the engine and of your modules.

Without the component, or with **None**, the mesh gets the rules that fit it. A name that no module registers does the same, and the log tells you.

## What the rules say

The values are in `FDetailValues`. They are in pixels of what a view shows. For a shadow, a pixel is one point of the shadow map, a **texel**.

| Value | Default | Meaning |
| --- | --- | --- |
| `Camera.Error` | `1` | How many times farther than `r.DetailError` a mesh may stray from its full shape. `2` gets simpler sooner, and `0.5` later |
| `Camera.LeastSize` | `0` | A mesh whose radius is smaller than this is not drawn. `0` draws it at any size |
| `Shadows.Error` | `1` | The same as `Camera.Error`, for the shadow |
| `Shadows.LeastSize` | `0.5` | A mesh whose radius is smaller than this casts no shadow |
| `ShadowMotion` | `0.5` | How far a mesh may move before its shadow is drawn again |
| `bShadowsTakeTurns` | `true` | When only the GPU moves a mesh, as the wind does, its shadow is drawn every few frames. `false` draws it in each frame in which it moves |

Higher values are faster, and you can see them sooner. Look at the result with `show clusterlevels` and `show detailerror`, see [View Modes](Views.md#cluster-levels).

## Add a kind of your own

Register the rules in your module's `Register`:

```cpp
#include "Rendering/Registries/MDetailRulesRegistry.h"

FDetailRules Coins;
Coins.Name = "Coins";
Coins.Values.Camera.LeastSize = 0.5f;
Coins.Values.Shadows.LeastSize = 4.0f;
Registries.GetRegistry<MDetailRulesRegistry>().Register(MoveTemp(Coins));
```

An object gets these rules when its **Detail Rules** component names them. To give them to meshes without a component, set `Fits`. It gets the mesh, its material, and whether the mesh sways or follows a pose:

```cpp
Characters.Fits = [](const FDetailSubject& Subject) { return Subject.bPosed; };
```

When several rules fit a mesh, the ones that were registered last win. So the rules of your game win over those of the engine. The engine asks once, when the mesh is placed.

## Change the rules of another module

`Change` edits rules that are already there. Modules register in the order in which they need each other, so your game can change what the engine registered:

```cpp
#include "Rendering/Libraries/LDetailRulesLibrary.h"

Registries.GetRegistry<MDetailRulesRegistry>().Change(LDetailRulesLibrary::Foliage, [](FDetailRules& Foliage)
{
    Foliage.Values.Shadows.Error = 1.0f;
});
```

## Values that depend on the view

`Adjust` runs once for each view in each frame, before anything is drawn. It gets the view and can change the values for it:

```cpp
Coins.Adjust = [](const FSceneView& View, FDetailValues& Values)
{
    if (!View.IsPerspective())
    {
        Values.Camera.LeastSize = 0.0f;
    }
};
```

There is one call for the whole kind, not one for each mesh. So it costs the same with ten meshes and with half a million.

When the values for shadows change, the engine draws the whole shadow map again. Do not let them change in every frame.

## How it works

1. When a mesh is placed, `MRenderer` asks the registry for its rules. The number of the rules goes into the record of the mesh on the GPU.
2. Before a view is drawn, `LDetailRulesLibrary::GetValues` collects what each of the rules gives in it. `LVulkanDetailRulesLibrary` writes that into two tables: one for the camera and one for the shadow map.
3. Each culled view knows how wide one of its pixels is, and where its table is. The shaders ask `DetailRules.slang` for the rule of a mesh, and multiply.

What the GPU moves, such as plants in the wind, writes an `FMovement` for each mesh: how far it is from its place, and how far it went since the last frame. Culling and shadows read only that. So they do not need to know what moved the mesh.
