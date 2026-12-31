# Animation

An **animation set** holds all that a character can play, by name: Idle, Walk, Attack. The **Animator** component plays it, on a sprite or on a model with bones. Your code says what the character does, and the Animator finds the picture or the clip for it.

For one animation that repeats, such as a torch, a [flipbook](Rendering.md#play-an-animation) is enough, or a [clip](Rendering3D.md#play-the-clip-of-a-model) for a model.

To make a set, refer to [Animation Sets](../Toolkit/AnimationSets.md). For a 3D character, refer to [Animated Models](../Toolkit/AnimatedModels.md). To decide without code what plays, refer to [Animation Graphs](../Toolkit/AnimationGraphs.md). This page shows how code plays both.

## Play a sequence

Add the module `Animation` to the **Dependencies** of your module. See [Modules](Modules.md).

```cpp
#include "Animation/Animators/Libraries/LAnimatorsLibrary.h"

void BHeroBehavior::OnFixedUpdate(float DeltaTime)
{
    const FVector2 Way = FindWay();
    LAnimatorsLibrary::Face(GetEntity(), Way);
    LAnimatorsLibrary::Play(GetEntity(), Way.IsNearlyZero() ? "Idle" : "Walk");
}
```

`Play` does nothing when the sequence plays already, so you can call it in each step.

| Function of `LAnimatorsLibrary` | Result |
| --- | --- |
| `Play(Entity, Sequence, Speed)` | Plays a sequence |
| `Restart(Entity, Sequence, Speed)` | Plays it from its start, also when it plays already |
| `Face(Entity, Facing)` | Turns the character. The sequence shows the nearest of its directions |
| `Dress(Entity, Layer, Set)` | Shows the pictures of another set, such as an armor. An empty asset takes it off |
| `GetNow(Entity, Layer)` | The sequence, its time, its length and its direction, of one layer if you name it |
| `FindBoxes(Entity, Name)` | The boxes that are there now, such as the reach of a sword |

## Let a graph decide

With an **animation graph**, your code does not say what plays. It gives values such as a speed, and the graph has the states and the rules between them. An Animator with a **Graph** plays what that says, and `Play` does nothing on it.

A value can also follow a property by itself, such as the velocity of a `Body2D`. Then a character that walks needs no code at all.

```cpp
void BHeroBehavior::OnFixedUpdate(float DeltaTime)
{
    LAnimatorsLibrary::SetFlag(GetEntity(), "Tired", Stamina < 10.0f);
    if (WantsToAttack())
    {
        LAnimatorsLibrary::Fire(GetEntity(), "Attack");
    }
}
```

| Function of `LAnimatorsLibrary` | Result |
| --- | --- |
| `SetNumber`, `SetFlag`, `SetText`, `SetDirection`, `SetPlace` | Gives a value of the graph a new value |
| `Fire(Entity, Name)` | Turns a trigger on, until an arrow uses it or its time is over |
| `Go(Entity, State)` | Goes to a state in the next step, whatever the arrows say |
| `IsIn(Entity, State)` | True while the character is in the state |
| `GetStates(Entity)` | The states it is in, from the outside in |
| `Explain(Entity)` | Each arrow out of the state, and why it is not taken |
| `Save(Entity)`, `Restore(Entity, Saved)` | Where the graph is, for a saved game |

The functions that set a value give false when the graph has no such value.

To see all of this while the game runs, choose the character and [open its graph](../Toolkit/AnimationGraphs.md#watch-it-in-the-game). In the console, `animation.show` lists it, `animation.set` changes a value and `animation.go` goes to a state.

### Play something over a graph

Sometimes your code wants one sequence now, such as a wave or a reaction to a hit, and you do not want a state for it. Put a **Slot** node into the graph. It shows what is linked to it, until code plays a sequence over it:

```cpp
LAnimatorsLibrary::PlayOver(GetEntity(), "Wave");
```

When the sequence is over, the graph shows again. It went on in the meantime.

| Function of `LAnimatorsLibrary` | Result |
| --- | --- |
| `PlayOver(Entity, Sequence, How)` | Plays a sequence over a slot. False when the graph has no such slot |
| `StopOver(Entity, Slot)` | Ends it early |
| `GetOver(Entity, Slot)` | The sequence that plays there now, or empty |

`FPlayOver` says more:

```cpp
FPlayOver How;
How.Slot = "Arms";
How.Speed = 1.5f;
LAnimatorsLibrary::PlayOver(GetEntity(), "Attack", How);
```

| Field | Default | Meaning |
| --- | --- | --- |
| `Slot` | empty | The name of the **Slot** node |
| `Speed` | 1 | 2 is twice as fast |
| `Start` | 0 | Where in the sequence it starts, in seconds |
| `Loop` | `AsTheSequence` | `Loop` plays it until `StopOver`, and `Once` plays it one time |
| `bHold` | false | It stays in its last pose, such as somebody who fell, until `StopOver` or until something else plays there |
| `Blend` | not set | How long it takes to come and to go, in seconds. The **Slot** node says it when this is not set |

## Hear what happens

The Animator tells what it does in `FAnimatorEvents`:

```cpp
#include "Animation/Animators/Types/FAnimatorEvents.h"

void BHeroBehavior::OnStart()
{
    FAnimatorEvents& Events = GetEntity().FindOrAddComponent<FAnimatorEvents>();
    Events.OnNotify.Add(this, &BHeroBehavior::OnNotify);
    Events.OnCompleted.Add(this, &BHeroBehavior::OnCompleted);
}
```

| Event | Fires when |
| --- | --- |
| `OnNotify` | A **Name** notify starts, or a flipbook shows a frame with an event |
| `OnNotifyEnd` | The range of a **Name** notify ends |
| `OnStarted` | A sequence starts |
| `OnLooped` | A sequence starts again by itself |
| `OnCompleted` | A sequence that does not loop reaches its end |
| `OnStateEntered` | The graph comes into a state |
| `OnStateLeft` | The graph leaves a state |
| `OnOverEnded` | A sequence that `PlayOver` started is over. It also says whether it came to its end. One with `bHold` tells this once, at its end |

## Add your own notify

A notify is something that happens at a time of a sequence. The engine has **Name**, **Box**, and each [action](Actions.md), such as **Play Sound**. For something that happens at once, [add an action](Actions.md#add-your-own-action), and flows have it too. For something that lasts, derive a struct from `FAnimationNotify`. It appears in the list after the next build.

```cpp
#include "Animation/AnimationSets/Types/FAnimationNotify.h"

// Shakes the camera while its range lasts
struct MSTRUCT(DisplayName("Shake"), Tooltip("Shakes the camera while its range lasts")) FShakeNotify final : public FAnimationNotify
{
    MPROPERTY(EditAnywhere, ClampMin(0))
    float Strength = 1.0f;

    void OnTick(const FAnimationNotifyRun& Run, float DeltaTime) const override;
};
```

`OnBegin` runs at the moment. A notify with a length also gets `OnTick` in each step and `OnEnd` at its end. `OnEnd` always runs, also when another sequence starts first.

## Characters in parts

A set can have **layers**, such as Body and Weapon. The first layer shows on the sprite of the Animator. Each other layer shows on a child entity with a sprite and an **Animation Layer** component, which names the layer. All layers play at the same time, and the game draws them as one.

`Dress` changes the pictures of one layer:

```cpp
LAnimatorsLibrary::Dress(GetEntity(), "Weapon", AxeSet);
```

A sequence that the other set does not have still shows the pictures of the first set.

An animation graph can also give a layer a sequence of its own, such as arms that attack while the legs walk. See [Characters in Parts](../Toolkit/CharactersInParts.md).

## Characters with a model

A set with a **Model** plays the clips of that model, and all on this page works the same way. Each sequence has a **Clip** in place of its pictures. The entity needs a Static Mesh component with the model beside its Animator.

- When the graph goes to another state, the character goes from one pose to the next within the **Blend** time of the arrow. A **Slot**, a **Select** and a **Random** node have such a time too.
- **Clip From** takes the clip of another model. Its bones need the same names.
- Things in its hands follow the bones. See [Put a thing in a hand](Rendering3D.md#put-a-thing-in-a-hand).
- A direction that follows a velocity is seen from the character: X is forward and Y is right.
- The graph can mix poses, such as arms that strike while the legs walk, or a hand that goes to a door handle. See [Blending Poses](../Toolkit/BlendingPoses.md).
- Layers, directions, skins and **Box** notifies are for pictures only.

## Crowds

Many characters can play at the same time. The engine helps with this:

- The graphs and the poses of several characters are worked out at once, on all cores of the processor.
- A character that looks small on the screen gets a new pose in every second to fourth step. The poses between them are blended, so you do not see it.
- A character whose mesh has `Visible` off gets no pose. Its graph and its notifies go on.
- A far character draws with fewer triangles, in the picture and in the shadows. See [Selene](Selene.md#characters).
- A character with something in its hand gets a pose in every step, so the thing stays in the hand.

To see what your characters cost, look for these zones in [Insights](Profiling.md):

| Zone | What it covers |
| --- | --- |
| `Animators.Find` | Finding the characters that move |
| `Animators.Step` | Their graphs and their poses |
| `Animators.Show` | The poses that the frame shows |

## Sets that are alike

Choose a **Base** for a set, and it has all of the base. It changes only what it names itself: a sequence with the same name replaces the pictures for the layers and directions that it has, and the notifies if it has any.

## Add your own node

Derive a struct from `FAnimationNode` to add a node to all animation graphs. It appears in the menu after the next build. `Describe` gives its title, its color and its pins. `Run` gives what it shows.

```cpp
#include "Animation/AnimationGraphs/Objects/MAnimationRun.h"
#include "Animation/AnimationGraphs/Types/FAnimationNode.h"

// Makes the character look the other way
struct MSTRUCT(DisplayName("Look Back"), Tooltip("Makes the character look the other way")) FLookBackNode final : public FAnimationNode
{
    void Describe(FGraphNodeDesc& Out) const override
    {
        Out.AddInput("Animation", PinType);
        Out.AddOutput("Animation", PinType);
    }

    void Run(MAnimationRun& Run, FAnimationOutput& Out) const override
    {
        Out = Run.RunInput("Animation");
        if (Out.Facing.IsSet())
        {
            Out.Facing = *Out.Facing * -1.0f;
        }
    }
};
```

Several characters run at the same time, so `Run` must only read: the entity, the world and the graph's values. Keep what the node remembers in `GetMemory()`, not in a static variable. The same holds for a [condition](Conditions.md) that a graph asks. To change something in the world, use a notify.

`Run` has what a node needs:

| Function of `MAnimationRun` | Result |
| --- | --- |
| `RunInput(Pin)` | What the node at an input gives |
| `LeaveInput(Pin, bGoesOn)` | For an input that you do not show now: it goes on unseen, or waits. Without this call, it starts anew when you run it again |
| `EndRound(Pin)` | True when the sequence of the input is over in this step |
| `Play(Sequence, …)` | Plays a sequence |
| `FindValue(Name)`, `AreTrue(Rules)` | A value of the graph, and whether rules hold |
| `TakeRandom()` | A number from 0 to 1, for a choice |
| `GetMemory()` | What the node keeps from step to step |

## Reference

### Animator

| Property | Default | Meaning |
| --- | --- | --- |
| `Set` | none | What it can play. Empty for the set of the graph |
| `Graph` | none | Decides what plays. Empty for `Sequence` |
| `Sequence` | empty | What it plays without a graph. Empty for the first sequence of the set |
| `Facing` | 1, 0 | Where it looks: X to the right and Y up |
| `Speed` | 1 | 2 is twice as fast, and a negative number plays backwards |
| `bPlaying` | true | False holds the frame it is on |
| `bIgnoreTimeScale` | false | True plays in real time while the game is in slow motion |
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
| `Clip` | empty | For a set with a model: the clip that it plays |
| `Model` | none | Another model that brings the clip. Empty for the model of the set |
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
| `Order` | 0 | 1 moves it in front of the next layer, -1 behind the one before, and -2 behind two |

A direction without a picture shows the picture of the nearest direction that has one.
