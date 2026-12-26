# Conditions

A condition is a question that is true or false while the game runs, such as "Speed > 5" or "the key is near". People pick conditions from a list and fill in their fields. Nobody writes code for them.

Add the module `Conditions` to the **Dependencies** of your module to use them in code. See [Modules](Modules.md).

## The conditions of the engine

| Condition | True when |
| --- | --- |
| **Value** | A value of the graph compares as you say, such as `Speed > 5` |
| **Property** | A property of an entity compares as you say, such as `Health.Current < 20` |
| **Near** | Another entity is within a distance |
| **All Of** | All conditions in its list are true |
| **Any Of** | At least one condition in its list is true |
| **Not** | Its own condition is false |

An empty **Entity** means the entity that the graph runs on. A name finds one of its children first, then any entity of the scene.

## Add your own condition

Derive a struct from `FCondition` in a header of your module. It appears in every list of conditions after the next build.

```cpp
#include "Conditions/Types/FCondition.h"
#include "World/Objects/MWorld.h"

// True at night, by the SClockSubsystem subsystem of this game
struct MSTRUCT(DisplayName("Is Night"), Tooltip("True after sunset")) FIsNightCondition final : public FCondition
{
    MPROPERTY(EditAnywhere, Tooltip("The hour at which the night starts"))
    float Sunset = 20.0f;

    [[nodiscard]] bool IsTrue(const FConditionRun& Run) const override
    {
        return Run.Entity.GetWorld()->GetSubsystem<SClockSubsystem>().GetHour() >= Sunset;
    }

    [[nodiscard]] FString GetText() const override { return FString("Is night"); }
};
```

| Function | Result |
| --- | --- |
| `IsTrue(Run)` | The answer. Keep it quick, because it can run in each step |
| `GetText()` | The condition in a few words, for nodes and lists |
| `GetNow(Run)` | What it looks at now, such as the hour. A person sees it while the game plays |
| `FindProblem()` | What is wrong with its fields, or an empty text |

`Run.Entity` is the entity that the graph runs on. `Run.FindValue(Name)` finds a value of the graph, and `Run.FindEntity(Name)` finds an entity by the rule above.

## Use conditions in your own component

```cpp
#include "Conditions/Libraries/LConditionsLibrary.h"

MPROPERTY(EditAnywhere)
TArray<TAnyOf<FCondition>> Needs;
```

```cpp
FConditionRun Run;
Run.Entity = GetEntity();
if (LConditionsLibrary::AreTrue(Needs, Run))
{
    Open();
}
```

When you ask in each step, keep an `MKnownEntities` beside the list and give it in `Run.Known`. Names are then looked up once, which matters in big scenes:

```cpp
#include "Conditions/Objects/MKnownEntities.h"

MKnownEntities Known; // a member of your behavior

Run.Known = &Known;
```

An empty list is true. `LConditionsLibrary::Explain(Needs, Run)` says which conditions are not true and what they see, such as `Speed > 5 (2.5 now)`.
