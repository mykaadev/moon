# Effects

An **Effect** is an asset with emitters: streams of particles that play together, such as the flames, the smoke and the sparks of a fire. An **Effect** component plays it where its entity is. The same effect works in 3D and in 2D scenes. For the ready-made ones, see the [picture guide](../Toolkit/Effects.md).

## Play an effect in code

If your game has C++ code from before, add `"Particles"` to the `Dependencies` of your game module. See [Modules](Modules.md).

An effect that belongs to an entity is a component:

```cpp
#include "Particles/Components/CEffectComponent.h"

CEffectComponent& Flame = Torch.AddComponent<CEffectComponent>();
Flame.Effect = FlameEffect; // an FAssetId, picked in the editor
Flame.bPlays = false;       // no more flames appear, and those there burn out
```

Turn `bPlays` on again to start it from its beginning.

An effect that plays once, such as a hit, needs no entity:

```cpp
#include "Particles/Subsystems/SEffectsSubsystem.h"

SEffectsSubsystem& Effects = *GetWorld().FindSubsystem<SEffectsSubsystem>();
Effects.Play(HitEffect, FTransform(HitLocation));
```

It is gone once its last particle is. `Play` gives an `FEffectPlay`, with which `Move`, `SetValue` and `Stop` find the effect later.

## Set values while it plays

A number of an effect can come from a value, such as `Heat`. The effect lists its values and what they are at first. An **Effect** component has a list of its own, and code sets them at any time:

```cpp
Effects.SetValue(Engine, "Heat", 2.5f);
```

## Emitters

| Property | Default | Effect |
|---|---|---|
| `Delay` | 0 s | How long after the effect it starts |
| `Duration` | 2 s | How long it lets particles appear |
| `bLoops` | true | Starts again after its `Duration` |
| `bFollows` | false | Its particles go along when the effect moves |
| `Most` | 1000 | How many particles it has at once, at most |

Emitters are drawn in their order: the last one is over the others.

## Modules

An emitter does nothing by itself. Its modules say what its particles do, and each does one thing. They work in this order, wherever they are in the list:

| Group | Modules |
|---|---|
| When particles appear | **Rate**, **Burst**, **Over Distance**, **After Another** |
| Where | **Ball**, **Box**, **Ring**; without one, all at the middle |
| What they are like at first | **Life**, **Speed**, **Size**, **Color**, **Turn** |
| What moves them | **Gravity**, **Wind**, **Drag**, **Turbulence**, **Pull** |
| How they change | **Size over Life**, **Color over Life**, **Speed over Life** |
| What they hit | **Collide**, **Ground** |

A number of a module is fixed, another one each time between two, a curve while the emitter runs, or a value.

**After Another** lets particles appear where those of another emitter of the effect are, such as splashes, trails and bursts.

| Property | Default | Effect |
|---|---|---|
| `Emitter` | none | The name of the emitter to wait for |
| `When` | `Goes` | `Appears`, `Hits`, `Goes`, or `Lives` for a trail |
| `Count` | 5 | How many appear each time. With `Lives`, how many in each second behind each particle |
| `Speed` | 0 | The share of the other particle's speed that they keep |
| `bColor` | false | They take the color of the other particle |

Such an emitter has no `Delay`, `Duration` or loops of its own: it runs as long as the other one. It can wait for one that waits itself.

**Collide** lets particles hit what has a collider: a **Collider 3D**, or a **Collider 2D** in a 2D scene. Sensors do not count.

| Property | Default | Effect |
|---|---|---|
| `Bounce` | 0.4 | How much of its speed a particle keeps when it bounces |
| `Friction` | 0.5 | How much a surface holds on to it. With 0 it slides as on ice, with 1 it stays on a slope |
| `Radius` | 0.5 | How much of it stays above the ground: with 0 its middle touches, with 1 its edge |
| `bGoes` | false | It is gone once it hits something |

**Ground** is one flat ground without a collider, and costs the least.

In a 2D scene, one with **2D Scene** on in its World Settings, particles stay on its plane. Y of a module is right on the picture and Z is up.

## The look

A **Sprite** is a picture that faces the camera, lies flat or tumbles.

| Property | Default | Effect |
|---|---|---|
| `Texture` | none | The picture; without one, a soft round dot |
| `Light` | `Own` | `Own` for what shines itself, `Scene` for smoke and dust that the lights of the scene shine on |
| `Brightness` | 1 | With `Own`: 1 is white on the screen, and more glows |
| `Blend` | `Cover` | `Cover` hides what is behind, `Add` adds light to it |
| `Faces` | `Camera` | `Up` lies flat, up as the effect sees it. `Way` faces the way it goes. `Tumbles` turns over an edge of its own, as fast as the **Turn** module says |
| `Lift` | 3 cm | With `Up`: how far into the ground it still shows |
| `Nearest` | 0 cm | Leaves out particles closer to the camera than this |
| `Softness` | 10 cm | How far in front of a surface it fades, so that it does not cut into it |
| `Stretch` | 0 s | Stretches it along its way, by as far as it goes in this time |
| `Columns`, `Rows` | 1 | How many pictures the texture has |
| `Pictures` | `OverLife` | Which of them it shows: from the first to the last, a random one, or so many each second |

A **Ribbon** is a band from each particle to the next, in the order in which they appeared.

| Property | Default | Effect |
|---|---|---|
| `Texture` | none | The picture on it, with its left end at the oldest particle; without one, soft edges |
| `TextureLength` | 0 cm | How much of the band one texture covers, again and again. 0 stretches it over the whole band |
| `Faces` | `Camera` | `Up` lies flat on the ground, or on the slope that a particle hit |
| `Softness`, `Lift` | 5 cm, 3 cm | As for a **Sprite** |
| `Light`, `Brightness`, `Blend` | | As for a **Sprite** |

Particles that come from another emitter with `Lives` make one band for each particle that they came from. A band ends where that particle, or the effect, is now. When an entity jumps, with `bTeleport` in its transform, no band goes along the jump.

A **Mesh** draws each particle as a mesh, together with the other meshes of the scene.

| Property | Default | Effect |
|---|---|---|
| `Mesh`, `Material` | none | What each is; without a material, those of the mesh |
| `Turns` | `Tumbles` | `Upright`, `Way` for its front to point ahead, or `Tumbles` |
| `Glow` | 1 | Multiplies the light that its material gives off |
| `bCastShadows` | true | Whether it casts shadows |

Its `Size` is the length of its longest side. Only the red, green and blue of its color count.

## Write a module

A module is a struct that derives from `FParticleModule`. This one keeps particles above the ground:

```cpp
#include "Particles/Types/FParticleModule.h"

struct MSTRUCT(DisplayName("Floor"), Tooltip("Keeps particles above a height")) FFloorModule final : public FParticleModule
{
    MPROPERTY(EditAnywhere, Units("cm"))
    float Height = 0.0f;

    void Move(FParticleRange& Range) const override
    {
        for (int32 Index = 0; Index < Range.Count; ++Index)
        {
            Range.SpeedZ[Index] = Range.Z[Index] < Height ? 0.0f : Range.SpeedZ[Index];
        }
    }
};
```

It needs no registration, and the [window of effects](../Toolkit/Effects.md#make-your-own-effect) shows it in the menu of its group. `Start` says what new particles are like, `Move` changes speeds in each step, and `Show` says what particles look like now. A module that lets particles appear overrides `Appear` and `GetGroup`.

- `Range` has an array for each number of a particle, such as `SpeedZ`. The processor takes several of them at once when a loop does the same for each.
- `Move` and `Show` run on several threads at once, so a module only writes to its `Range`.
- With `Faces` set to `Up`, `Show` can write to `Range.Facing`, the way each particle faces. So each can lie on a slope of its own.
- `Range.Moment.Scene` answers what a particle hits: `Cast` for a line, and `IsClear` for a whole box at once. A module that uses it returns `EParticleGroup::Hits`, so that it runs after those that change the speed.
- `Range.TellHit(Index, Place)` says that a particle hit something at a place, so that **After Another** hears of it.
- A look of your own derives from `FParticleLook`.

## How it works

1. **Steps.** In each frame, each emitter lets go of the particles whose life is over and adds new ones. Then the particles move, 512 at a time, spread over the processor's cores.
2. **Between frames.** New particles appear at their own moment of the frame, and along the way that the effect moved. So a fast effect leaves no gaps at a low frame rate.
3. **Picture.** All particles of a view are one draw. The farthest effect comes first, and in it, particles that cover what is behind them are sorted from far to near.
4. **Light.** Lit particles get the sun, the shadows in the air, the sky and the lamps near them, worked out at their corners. Fog lies over them as over everything else.
5. **Collisions.** A particle looks a tenth of a second ahead. While nothing is in its way it asks nothing more, and one that lies still only looks now and then whether the ground is still there.
6. **Smooth edges.** Particles are drawn after the [edges are smoothed](AntiAliasing.md), so fast sparks leave no trail.

In a 2D scene they are drawn among the sprites instead, by `DrawOrder`.

## Cost

A scene without effects does nothing. An effect that loops rests while no camera sees it, and catches up when one does.

The zone `Effects.Update` tells the time to move particles, `Render.WriteParticles` the time to hand them to the graphics card, and `GPU.Particles` the time to draw them. See [Profiling](Profiling.md).

- Large particles that lie over each other cost the graphics card most. Use fewer and denser ones for smoke.
- `Turbulence` and `Collide` cost the most of the modules. For sparks over a flat floor, `Ground` does the same for less.

## Limits

- In a 2D scene, particles that are meshes lie behind the sprites, as all meshes do. Use a **Sprite** to have them among the sprites.
- Particles do not hit each other, and they push nothing. A fast collider can pass through them.
- Pictures and bands cast no shadow, and water and glass do not mirror them.
- The views of the scene other than **Lit** do not show them.

## Source

| Type | Responsibility |
|---|---|
| `FEffect`, `FParticleEmitter` | What an asset holds |
| `FParticleModule`, `FParticleLook` | The bases of modules and looks |
| `CEffectComponent` | Plays an effect at an entity |
| `SEffectsSubsystem` | Plays the effects of a world and gives them to the views |
| `LParticleStepsLibrary` | Takes the steps of an emitter |
| `LParticleBandsLibrary` | Lets a band go along particles |
| `LVulkanParticlesLibrary` | Draws them |
| `MEffectEditor` | The window |

The code is in `Engine/Source/Features/Particles`, the window in `Engine/Source/Editor/EffectEditor`, and the drawing in `Engine/Source/Engine/Rendering`.
