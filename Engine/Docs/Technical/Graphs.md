# Graphs

A **graph** is an asset of nodes with links between them, such as a skill tree, a conversation or the steps of a quest. You write what a node holds. The engine gives you the asset type, its file, and commands that change it, with undo.

This page is about graphs that your own code reads. For steps that run one after the other, use a [flow](Flows.md): the engine runs it for you. `Projects/Sandbox` has an example of both:

| Example | Code | Asset |
| --- | --- | --- |
| A skill tree, which the game only reads | `Source/Sandbox/Private/Sandbox/Types/SandboxSkillTree.h` | `Skills/HeroSkills` |
| A talk, which is a type of flow | `Source/Sandbox/Private/Sandbox/Types/SandboxTalk.h` | `Flows/KeeperTalk` |

## Make a kind of graph

You need three structs in a header: what a node holds, the node, and the graph.

**1. What a node holds.** Derive a struct from `FGraphValue` and mark it with `Kind`. Then derive one struct from it for each type of node:

```cpp
#include "Core/Reflection/Types/TAnyOf.h"
#include "World/Graphs/Types/GraphKindTypes.h"

struct MSTRUCT(Kind, DisplayName("Skill")) FSkill : public FGraphValue
{
    MPROPERTY(EditAnywhere, ClampMin(0))
    int32 Cost = 1;

    void Describe(FGraphNodeDesc& Out) const override
    {
        Out.Summary = FString::Format("{} points", Cost);
        Out.AddInput("Needs", "Skill", true);
        Out.AddOutput("Opens", "Skill");
    }
};

struct MSTRUCT(DisplayName("Dash"), Tooltip("Moves the hero quickly")) FDashSkill final : public FSkill
{
    MPROPERTY(EditAnywhere, Units("cm"))
    float Distance = 400.0f;
};
```

The build finds `FDashSkill`, so you do not register it. Another module can add more types of nodes in the same way.

**2. The node.** It holds one value of your kind:

```cpp
struct FSkillNode final : public FGraphNode
{
    MPROPERTY(EditAnywhere)
    TAnyOf<FSkill> Value;
};
```

**3. The graph.** It has a list of nodes and a list of links. Give it more properties if the whole graph needs values:

```cpp
struct MSTRUCT(DisplayName("Skill Tree"), Tooltip("the skills of a hero")) FSkillTree final
{
    MPROPERTY()
    TArray<FSkillNode> Nodes;

    MPROPERTY()
    TArray<FGraphLink> Links;

    MPROPERTY()
    TArray<FGraphComment> Comments;

    MPROPERTY()
    TArray<FGraphGroup> Groups;

    MPROPERTY(EditAnywhere)
    int32 StartPoints = 3;
};
```

`Comments` and `Groups` are optional. Without them, the graph has no comments or groups.

**4. Register the graph** in `Register` of your module. The module needs `"World"` in its `Dependencies`:

```cpp
#include "World/Graphs/Libraries/LGraphKindsLibrary.h"

LGraphKindsLibrary::Register<FSkillTree>(Registries);
```

Now `asset.create HeroSkills --type=SkillTree` makes a skill tree. The name of the asset type is the name of the struct without its `F`.

## Say what a node shows

`Describe` fills an `FGraphNodeDesc` from the values of the node:

| Member | Use |
| --- | --- |
| `Title` | The text on the node. Without it, the display name of the type |
| `Subject` | What the node is about, such as the name of an entity. It shows beside the title |
| `Summary` | A line about its values |
| `Icon`, `Hue` | Its icon and the color of it |
| `AddInput(Name, Type)` | A pin on the left, for a value that the node takes. It takes one link. Pass `true` last to allow many |
| `AddOutput(Name, Type)` | A pin on the right, for a value that the node gives. It takes many links. Pass `false` last to allow only one |
| `AddInput(Name, Type).Hue` | The color of the pin and its links. Without it, each type has its own color |
| `AddField(Name)` | A field without a pin, for a property that no link gives, such as a choice from a list |
| `AddExecute()`, `AddExit()` | The pins that say what runs next. Refer to [Nodes that run](#nodes-that-run) |
| `Problems.Add(Text)` | Something that is wrong with its values, such as `"has no cooldown"`. Keep it short: the node has one line for it |

The box shows the name of a pin only where people need it to tell pins apart. Set `Label` of a pin to always show a text.

### Keep nodes small

People read a graph faster when its nodes show only what matters most. `AddInput` and `AddField` give the pin, and its `Show` says when it is there:

| `Show` | The pin or the field shows |
| --- | --- |
| `EGraphShow::Always` | Always. This is the default |
| `EGraphShow::WhenSet` | While its value is not the one that a new node has |
| `EGraphShow::WhenOpen` | Only while the node is open |

```cpp
Out.AddInput("Seconds");
Out.AddInput("Easing").Show = EGraphShow::WhenSet;
```

A pin with a link always shows. A double click opens a node and shows the rest, and the Details have every value.

Links join an output and an input of the same `Type`. When a pin takes only one link, a new link replaces the old one.

### Nodes that run

A [flow](Flows.md) runs one node after the other, and you can add steps to it. To write a runner of your own instead, derive the base of these nodes from `FGraphStep` in place of `FGraphValue`. Each node then has two pins, which the editor draws as arrows:

| Pin | Use |
| --- | --- |
| **Execute**, on the left | Runs the node. It takes many links |
| **Exit**, on the right | Runs the next node when this one is done, or when what it waits for has happened. It takes one link |

An **Execute** pin links only to an **Exit** pin. For the values that a node takes and gives, add inputs and outputs:

```cpp
struct MSTRUCT(DisplayName("Delay"), Tooltip("Waits, then goes on")) FDelayStep final : public FQuestStep
{
    MPROPERTY(EditAnywhere, ClampMin(0), Units("s"))
    float Seconds = 1.0f;

    void Describe(FGraphNodeDesc& Out) const override
    {
        FQuestStep::Describe(Out);
        Out.AddInput("Seconds");
        Out.AddOutput("Waited", "Float");
    }
};
```

An input with the name of a property takes the value of this property while no link ends at it. People set the value right on the node. The input also gets its type from the property: `Bool`, `Int`, `Float`, `Text`, `Name`, `Vector2`, `Vector`, `Rotation`, `Color`, the type of an asset, or the name of an enum.

Here `FQuestStep` is your base struct, which derives from `FGraphStep`. A node can have other pins that run. A node with two ways out does not call the function of its base:

```cpp
Out.AddExecute();
Out.AddExit("Yes");
Out.AddExit("No");
```

### Let people pick what a node looks at

Do not write a node for each value that your game compares. Give people the property and the comparison to pick, as the step **Compare** of a flow does:

```cpp
MPROPERTY(EditAnywhere, Options("EntityProperties"))
FString Value;

MPROPERTY(EditAnywhere)
EComparison Is = EComparison::AtLeast;

MPROPERTY(EditAnywhere)
FString With = "1";
```

In `Describe`, both values get a pin that takes a number. The comparison stands before the second value, in its row:

```cpp
Out.AddInput("Value", "Float");
Out.AddInput("With", "Float").Before = "Is";
```

In the game, `LEntityPropertiesLibrary` reads the property and compares it:

```cpp
#include "World/Libraries/LEntityPropertiesLibrary.h"

const TResult<FString> Now = LEntityPropertiesLibrary::ReadText(Entity, Value);
const bool bYes = Now.IsOk() && LEntityPropertiesLibrary::Compare(*Now, Is, With);
```

This works for numbers, for `true` and `false`, for texts and for the values of an enum. To read a number in every frame, call `LEntityPropertiesLibrary::Parse` once, and then `FindValue` and `ReadNumber`.

### Start and run

The node where a graph starts has only `AddExit()`. The engine keeps the graph and checks the links. The code of your game goes from node to node and does the work.

### Nodes without pins

A node without pins is joined by arrows. Two such nodes can have several arrows between them, and an arrow can go back to the node where it starts. Use this for states, such as **Walk** and **Run**.

To write on an arrow when it is taken, add `Describe` to the struct of your links:

```cpp
struct MSTRUCT() FTransition final : public FGraphLink
{
    MPROPERTY(EditAnywhere)
    FString When;

    void Describe(FGraphLinkDesc& Out) const { Out.Label = When; }
};
```

Set `bOpens` in `Describe` of a node that others lie in, such as a state machine. A double click then opens it.

### One pin for each element of a list

A choice in a conversation has one output for each answer. Give each answer an id, and use it as the name of the pin:

```cpp
struct FAnswer final
{
    MPROPERTY(AutoId)
    FString Id;

    MPROPERTY(EditAnywhere)
    FString Text;
};
```

`AutoId` tells the tools to fill `Id` with a new id. An answer keeps its links when you change its text or its place in the list.

## Check a graph

Three functions of the graph are optional:

```cpp
/** Says why no link can go from From to To */
[[nodiscard]] static TResult<void> CanLink(const FSkill& From, const FSkill& To);

/** True when what passes through a pin of the type Out fits one of the type In */
[[nodiscard]] static bool CanJoin(FName Out, FName In);

/** Finds what is wrong with the whole graph */
void Check(TArray<FGraphProblem>& Out) const;
```

`CanLink` runs before a tool makes a link, after the check of the pins. Without `CanJoin`, only pins of the same type can be linked. `graph.check` lists what `Check` and the nodes report, and the links that lead nowhere.

## Read a graph in the game

The game reads a graph through `SDataLibrarySubsystem`, like a [data file](Assets.md):

```cpp
#include "World/DataFiles/Subsystems/SDataLibrarySubsystem.h"

// In a behavior, with MPROPERTY(EditAnywhere, AssetType("SkillTree")) FAssetId Tree;
if (const FSkillTree* const Skills = GetWorld().FindSubsystem<SDataLibrarySubsystem>()->Find<FSkillTree>(Tree))
{
    for (const FSkillNode& Node : Skills->Nodes)
    {
        if (const FDashSkill* const Dash = Node.Value.Find<FDashSkill>())
        {
            Distance = Dash->Distance;
        }
    }
}
```

A link holds the ids of its nodes in `From` and `To`, and the names of its pins in `Out` and `In`. Comments, groups, notes and places change nothing in the game.

## Change a graph with commands

You can build a whole graph with [commands](CommandLine.md), in the editor, in a script or with an AI program:

```text
asset.create HeroSkills --type=SandboxSkillTree
graph.add HeroSkills --type=SandboxPassiveSkill --id=health --values={ Title = "Strong Heart" }
graph.add HeroSkills --type=SandboxActiveSkill --id=dash --from=health
graph.set HeroSkills --part=dash --path=Cooldown --value=3
graph.check HeroSkills
```

`--id` names a node, so that later commands can use it. Without it, the node gets a new id, and the command prints it.

## Add to the menus

A command of your project can stand in the menus of the Graph Editor. Give it the name of a menu in `Menus`, and the inputs that it needs. [Editor](Editor.md#add-a-command) shows how to make a command.

| Menu | Opens on | Gives |
| --- | --- | --- |
| `Graph.Node` | A node, a group or a comment | `node` or `comment`, and `pin` when the mouse is on a pin, such as `wait.Exit` |
| `Graph.Link` | A line | `link`, `from` and `to`. The last two are pins, such as `wait.Exit` |
| `Graph.Canvas` | An empty place, and the button **Add Node** | |

Each menu also gives `graph`, `kind` and `at`, the place of the mouse. A command with a required input that a menu does not give does not show there. So a command that needs `pin` shows only on pins.

To show your command in one kind of graph only, write the name of the graph's struct without the `F` in the middle. `Flow` stands for every type of flow:

```cpp
FCommandDesc Delay("mygame.add-delay", "Add Delay");
Delay.Inputs = {FCommandInput::MakeRequired("graph", "asset", "The graph"), FCommandInput::MakeRequired("link", "link id", "The link")};
Delay.Menus = {"Graph.Flow.Link"};
Delay.bUndoable = true;
Delay.ChangesInput = "graph";
```

In `Run`, change the graph with [the commands above](#change-a-graph-with-commands). Set `bUndoable`, and write the name of the input with the graph in `ChangesInput`. Then one undo in the tab of the graph takes back all of it. `sandbox.add-delay` in `Projects/Sandbox/Source/Sandbox/Private/Sandbox/Commands/Libraries/LSandboxCommandsLibrary.cpp` does this.

## Add a panel to the window

The window of your graph can have a panel of its own on the left, such as the preview of an [animation graph](../Toolkit/AnimationGraphs.md). Write it in an [editor module](Modules.md):

```cpp
#include "Authoring/Graphs/Objects/MGraph.h"
#include "EditorFramework/EditorContext/Interfaces/IEditorContext.h"
#include "EditorFramework/EditorRegistries/Registries/MGraphPaneRegistry.h"
#include "EditorFramework/Graphs/Objects/MGraphPane.h"
#include "UI/Libraries/LUILibrary.h"

// Counts the skills
class MSkillPane final : public MGraphPane
{
public:
    void Read(const MGraph& Graph) override
    {
        Count = Graph.GetNodeCount();
    }

    void Draw([[maybe_unused]] FVector2 Size) override
    {
        LUILibrary::Text(FString::Format("{} skills", Count));
    }

private:
    int32 Count = 0;
};
```

Register it with the kind of your graph, in `Register` of the module:

```cpp
FGraphPaneDesc Pane;
Pane.Id = "MyGame.Skills";
Pane.Kind = "SkillTree";
Pane.Title = "Skills";
Pane.Create = [](IEditorContext&, FAssetId) -> TUniquePtr<MGraphPane>
{
    return MakeUnique<MSkillPane>();
};
Registries.GetRegistry<MGraphPaneRegistry>().Register(MoveTemp(Pane));
```

| Function | Use |
| --- | --- |
| `Read` | Takes the graph, when the window opens and after each change |
| `Update` | Lights nodes and lines in each frame, such as the state that is active |
| `Draw` | Draws the panel. To change the graph, run [its commands](#change-a-graph-with-commands) |
| `GetDropType`, `Drop` | Say what becomes of something that a person drags from the panel into the graph |

`Pane.Check` finds problems that only the editor knows, such as the name of an animation that is gone. The nodes show them in red.

## The file

The file of a graph is text. Each node, link, comment and group is a part of its own, so version control can merge the changes of two people:

```toml
[SandboxSkillTree]

[[SandboxSkillTree.Nodes]]
Id = "health"
Value = { Type = "SandboxPassiveSkill", Title = "Strong Heart" }

[[SandboxSkillTree.Links]]
Id = "3fa2c1d0"
From = "health"
Out = "Opens"
To = "dash"
In = "Needs"
```

When no module has the type of a node, the node stays in the file with its values and its links. `graph.check` reports it. It works again when the module is back.
