# Flows

A **flow** is a graph of steps that run one after the other while the game plays: a door that opens, a cutscene, a quest, a conversation. The engine brings the steps that every game needs. You add your own steps, and your own types of flow.

[Flows in the editor](../Toolkit/Flows.md) shows how to build one without code. This page is about the code.

## Start a flow

`SFlowsSubsystem` runs every flow of a world, side by side. Give it a flow, and the entity that the flow is about:

```cpp
#include "Flows/Subsystems/SFlowsSubsystem.h"

// MPROPERTY(EditAnywhere, AssetType("Flow")) FAssetId Flow;
SFlowsSubsystem& Flows = *GetWorld().FindSubsystem<SFlowsSubsystem>();
const TResult<int32> Run = Flows.Play(Flow, GetEntity());
```

`Play` gives the number of the run, which the other functions take. A flow about an entity ends with it. Flows that start with a scene need no code: they stand in the [World Settings](../Toolkit/Flows.md#make-a-door-that-opens).

| Function | Use |
| --- | --- |
| `Play` | Starts a flow and gives the number of its run. It also takes an `FFlowPlay`, with who plays which part and a name for saves |
| `Stop` | Ends a run where it is |
| `Skip` | Takes a run to the next step that needs a player, as if all before were over |
| `Jump` | Takes a run to any step, as if the steps on the shortest way to it were over |
| `Send` | Sends a signal, which the step **Wait for Signal** waits for |
| `GetAnswers`, `Answer` | The answers that a step waits for, and what the player chose |
| `Find`, `GetRuns` | The runs, with where they are and their values |
| `OnStep`, `OnLeft`, `OnEnded`, `OnSignal` | [Events](Gameplay.md) that a behavior can bind to |

## Run flows in flows

The step **Run Flow** starts another flow and waits for its end. That flow can run others, also itself, such as a quest whose parts are the same quest again. When the outer flow ends, all flows that it waits for end too. At most 32 flows can run each other, so give a flow that runs itself a way to end.

Flows with the same **Channel** take turns: the next one starts when the one before it is over.

## See all flows

Type `flows` in the [console](SettingsAndConsole.md) of the game or the editor. Every flow that runs shows over the game: the steps where it is, what each step waits for, and how far it is. A flow stands below the one that waits for it. Type `flows` again to hide them.

## Name the entities

A flow is an asset, so it cannot point at an entity of a scene. Its steps hold names. A name means, in this order:

1. The entity that plays the part with that name, from `Roles` of `FFlowPlay`.
2. The child with that name of the entity that the flow is about.
3. Any entity with that name.

An empty name means the entity that the flow is about. So one flow works for every door that has a child named *Wing*.

## Write a step

Derive a struct from `FFlowStep`. The build finds it, and it is in the menu of every flow:

```cpp
#include "Flows/Objects/MFlowRun.h"
#include "Flows/Types/FFlowStep.h"

struct MSTRUCT(DisplayName("Give Coins"), Tooltip("Gives the player coins")) FGiveCoinsStep final : public FFlowStep
{
    MPROPERTY(EditAnywhere, ClampMin(0))
    int32 Coins = 10;

    void Describe(FGraphNodeDesc& Out) const override
    {
        FFlowStep::Describe(Out); // Execute and Exit
        Out.AddInput("Coins");
    }

    void Update(MFlowRun& Flow) const override
    {
        FindPurse(Flow.GetWorld()).Coins += Flow.GetInput("Coins", Coins);
        Flow.Exit();
    }
};
```

A step is the same for every run, so it keeps nothing itself. What changes is in `MFlowRun`:

| Function | Use |
| --- | --- |
| `Exit(Pin)` | Leaves the step. Without it, `Update` runs again in the next fixed step |
| `Fire(Pin)` | Runs what is linked to a pin, and stays |
| `GetTime`, `IsFirst`, `GetCount` | How long the flow is in the step, whether it just came, and how often it came |
| `GetInput(Pin, Own)` | The value that a link brings, or the one on the node |
| `SetOutput(Pin, Value)`, `FindOutput` | Gives a value to other nodes, or keeps one for the step itself |
| `FindEntity(Name)`, `GetEntity`, `GetWorld` | What the step works on |
| `FindValue`, `SetValue` | The values of the flow |

These functions of a step are optional:

| Function | Write it when |
| --- | --- |
| `End` | `Update` began something that must end, also when the flow is stopped |
| `Settle` | The step changes the world for good. It makes the world as it is after the step, for a skip, for a loaded save and for **Play From Here**. Say where things end, not how far they go |
| `GetSkipExit` | Nobody can skip the step: give an empty text |
| `AddAnswers` | The step waits for a choice of the player |
| `Explain`, `GetProgress` | A person who tries the flow wants to know what it waits for, and how far it is |
| `Give` | The node has no **Execute** and only gives values |

## Make your own type of flow

Derive a struct from `FFlow` for a dialogue, a quest or a tutorial. It is its own type of asset, with its own icon and its own properties:

```cpp
#include "Flows/Libraries/LFlowsLibrary.h"

struct MSTRUCT(DisplayName("Dialogue"), Tooltip("what people say to each other")) FDialogue final : public FFlow
{
    MPROPERTY(EditAnywhere)
    FString Speaker;
};

// In Register of your module, which has "Flows" in its Dependencies
FAssetTypeDesc Look;
Look.Icon = EUIIcon::BookOpen;
LFlowsLibrary::Register<FDialogue>(Registries, MoveTemp(Look));
```

A dialogue goes wherever a flow goes: into the World Settings, and into the step **Run Flow** of a quest. Its window has the same tools.

A step that asks the player gives its answers in `AddAnswers`, and has one pin for each:

```cpp
void AddAnswers(MFlowRun& Flow, TArray<FFlowAnswer>& Out) const override
{
    for (const FChoice& Choice : Choices)
    {
        FFlowAnswer& Answer = Out.Emplace();
        Answer.Exit = Choice.Id;
        Answer.Text = Choice.Text;
    }
}
```

Its `Update` does nothing, so the flow stays until your game calls `Answer`. Bind a behavior to `OnStep` to show the question, and to `OnLeft` to hide it.

## Save where flows are

Give the flow a **Save Name** in the World Settings, or set `Name` of `FFlowPlay`. Then put the result of `Save` in your [save game](SaveGames.md):

```cpp
MPROPERTY()
TArray<FFlowState> Flows;

Save.Flows = GetWorld().FindSubsystem<SFlowsSubsystem>()->Save();
```

After loading, call `Restore` before the flows start, such as in `OnSetup` of your game. A flow with the same name then goes on where it was, and one that was over stays over. Each step that ran before makes the world as it left it, through `Settle`.

A flow keeps its values, its signals and where it is. It does not keep what your own code changed: save that yourself.
