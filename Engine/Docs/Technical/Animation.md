# 2D Animation

An **animation set** holds all that a character can play, by name: Idle, Walk, Attack. The **Animator** component plays it on a sprite. Your code says what the character does, and the Animator finds the picture for it.

For one animation that repeats, such as a torch, a [flipbook](Rendering.md#play-an-animation) is enough.

To make a set, refer to [Animation Sets](../Toolkit/AnimationSets.md). This page shows how code plays it.

## Play a sequence

Add the module `Animation` to the **Dependencies** of your module. See [Modules](Modules.md).

```cpp
#include "Animators/Library/FAnimators.h"

void MHero::OnFixedUpdate(float DeltaTime)
{
    const FVector2 Way = FindWay();
    FAnimators::Face(GetEntity(), Way);
    FAnimators::Play(GetEntity(), Way.IsNearlyZero() ? "Idle" : "Walk");
}
```

`Play` does nothing when the sequence plays already, so you can call it in each step.

| Function of `FAnimators` | Result |
| --- | --- |
| `Play(Entity, Sequence, Speed)` | Plays a sequence |
| `Restart(Entity, Sequence, Speed)` | Plays it from its start, also when it plays already |
| `Face(Entity, Facing)` | Turns the character. The sequence shows the nearest of its directions |
| `Dress(Entity, Layer, Set)` | Shows the pictures of another set, such as an armor. An empty asset takes it off |
| `GetNow(Entity)` | The sequence, its time, its length and its direction |
| `FindBoxes(Entity, Name)` | The boxes that are there now, such as the reach of a sword |

## Hear what happens

The Animator tells what it does in `FAnimatorEvents`:

```cpp
#include "Animators/Components/AnimatorComponents.h"

void MHero::OnStart()
{
    FAnimatorEvents& Events = GetEntity().FindOrAddComponent<FAnimatorEvents>();
    Events.OnNotify.Add(this, &MHero::OnNotify);
    Events.OnCompleted.Add(this, &MHero::OnCompleted);
}
```

| Event | Fires when |
| --- | --- |
| `OnNotify` | A **Name** notify starts, or a flipbook shows a frame with an event |
| `OnNotifyEnd` | The range of a **Name** notify ends |
| `OnStarted` | A sequence starts |
| `OnLooped` | A sequence starts again by itself |
| `OnCompleted` | A sequence that does not loop reaches its end |

## Add your own notify

A notify is something that happens at a time of a sequence. The engine has **Name**, **Sound**, **Spawn Prefab** and **Box**. Derive a struct from `FAnimationNotify` to add another. It appears in the list after the next build.

```cpp
#include "AnimationSets/FAnimationNotify.h"

// Shakes the camera
struct MSTRUCT(DisplayName("Shake"), Tooltip("Shakes the camera")) FShakeNotify final : public FAnimationNotify
{
    MPROPERTY(EditAnywhere, ClampMin(0))
    float Strength = 1.0f;

    void OnBegin(const FAnimationNotifyRun& Run) const override;
};
```

`OnBegin` runs at the moment. A notify with a length also gets `OnTick` in each step and `OnEnd` at its end. `OnEnd` always runs, also when another sequence starts first.

## Characters in parts

A set can have **layers**, such as Body and Weapon. The first layer shows on the sprite of the Animator. Each other layer shows on a child entity with a sprite and an **Animation Layer** component, which names the layer. All layers play at the same time.

`Dress` changes the pictures of one layer:

```cpp
FAnimators::Dress(GetEntity(), "Weapon", AxeSet);
```

A sequence that the other set does not have still shows the pictures of the first set.

## Sets that are alike

Choose a **Base** for a set, and it has all of the base. It changes only what it names itself: a sequence with the same name replaces the pictures for the layers and directions that it has, and the notifies if it has any.

## Reference

### Animator

| Property | Default | Meaning |
| --- | --- | --- |
| `Set` | none | What it can play |
| `Sequence` | empty | What it plays. Empty for the first sequence of the set |
| `Facing` | 1, 0 | Where it looks: X to the right and Y up |
| `Speed` | 1 | 2 is twice as fast, and a negative number plays backwards |
| `bPlaying` | true | False holds the frame it is on |
| `Skins` | empty | Sets that dress it, the last one on top |

### Animation Layer

| Property | Default | Meaning |
| --- | --- | --- |
| `Layer` | empty | The layer of the set that the sprite shows |

### Sequence

| Property | Default | Meaning |
| --- | --- | --- |
| `Name` | empty | What code plays it by |
| `Category` | empty | The folder that it lies in, only for people |
| `bLoop` | true | False stays on the last frame |
| `Directions` | 1 | In how many directions it is drawn, spread evenly |
| `FirstAngle` | 0 | Where the first direction points: 0 is right, 90 is up |

### Picture

| Property | Default | Meaning |
| --- | --- | --- |
| `Layer` | empty | The layer. Empty for the first one |
| `Direction` | 0 | The direction, counted from 0 |
| `Flipbook` | none | What it shows |
| `bMirror` | false | Shows it the other way around, so one flipbook serves left and right |
| `Offset` | 0, 0 | Moves the picture, in centimeters: right and up |
| `Order` | 0 | 1 moves it in front of the next layer, and -1 behind the one before |

A direction without a picture shows the picture of the nearest direction that has one.
