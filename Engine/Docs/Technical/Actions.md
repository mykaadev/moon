# Actions

An action is something that happens at once, such as a sound that plays or a lamp that goes out. People pick actions from a list and fill in their fields. The same actions are in the steps of a [flow](Flows.md), at a moment of an [animation](Animation.md), and in your own components and data.

## The actions of the engine

| Action | What it does | Module |
| --- | --- | --- |
| **Play Sound** | Plays a [sound](Audio.md), where an entity is or everywhere | Audio |
| **Play Effect** | Plays an [effect](Effects.md) once | Particles |
| **Spawn Prefab** | Makes an instance of a prefab | World |
| **Turn On or Off** | Shows an entity and lets it run, or hides and stops it | World |

An empty **Entity** means the entity that the action is about. A name finds one of its children first, then any entity of the scene. **Offset** is a way from the entity, as it faces: X ahead, Y to the right and Z up. In a 2D scene Y is right and Z is up, and a mirrored character mirrors it.

## Add your own action

Derive a struct from `FAction` in a header of your module. It appears in every list of actions after the next build.

```cpp
#include "World/Actions/Types/FAction.h"

// Gives health back
struct MSTRUCT(DisplayName("Heal"), Tooltip("Gives health back")) FHealAction final : public FAction
{
    MPROPERTY(EditAnywhere, ClampMin(1))
    int32 Amount = 10;

    MPROPERTY(EditAnywhere, DisplayName("Entity"))
    FString Who;

    TResult<void> Run(const FActionRun& Run) const override
    {
        const FEntity Entity = Run.FindEntity(Who);
        if (!Entity.HasComponent<CHealthComponent>())
        {
            return MakeError("'{}' has no health.", Entity.GetName());
        }
        Entity.EditComponent<CHealthComponent>().Current += Amount;
        return {};
    }
};
```

| Function | What it is for |
| --- | --- |
| `Run(Run)` | Does it. The text of an error goes to the log, with the step or the animation that asked |
| `Settle(Run)` | Makes the world as it is after the action, for a flow that a player skips or loads. Leave it out for what leaves nothing behind, such as a sound |
| `Describe(Out)` | Sets the icon, the color and the subject of a node with the action |
| `FindProblem()` | What is wrong with its fields, or an empty text |

A flow gives each number, flag and vector of the action an input, so a link can bring its value.

`Run.FindEntity(Name)` finds an entity by the rule above, and `Run.FindPlace(Name, Offset)` gives a place beside it, in 2D and in 3D.

What takes time is no action. Make it a [step of a flow](Flows.md).

## Use actions in your own component

```cpp
MPROPERTY(EditAnywhere)
TArray<TAnyOf<FAction>> OnOpen;
```

```cpp
FActionRun Run;
Run.Entity = GetEntity();
for (const TAnyOf<FAction>& Action : OnOpen)
{
    if (Action.IsSet())
    {
        (void)Action.Get()->Run(Run);
    }
}
```
