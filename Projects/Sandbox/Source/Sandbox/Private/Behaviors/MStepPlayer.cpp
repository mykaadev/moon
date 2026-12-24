#include "Behaviors/MStepPlayer.h"

#include "DataFiles/MDataLibrary.h"
#include "World/MWorld.h"

/** The most steps in one frame, so that steps in a loop that take no time do not stop the game */
static constexpr int32 MostSteps = 32;

void MStepPlayer::OnStart()
{
    Run.Entity = GetEntity();
    const FSandboxSteps* const Graph = GetWorld().FindSubsystem<MDataLibrary>()->Find<FSandboxSteps>(Steps);
    const FSandboxStepNode* const Start = Graph == nullptr ? nullptr : Graph->Nodes.FindByPredicate([](const FSandboxStepNode& Node)
    {
        return Node.Value.Find<FSandboxStartStep>() != nullptr;
    });
    Run.Node = Start != nullptr ? Start->Id : FString();
}

void MStepPlayer::OnUpdate(float DeltaTime)
{
    // The graph is found each time, as an editor can change it while the game plays
    const FSandboxSteps* const Graph = Run.Node.IsEmpty() ? nullptr : GetWorld().FindSubsystem<MDataLibrary>()->Find<FSandboxSteps>(Steps);
    if (Graph == nullptr)
    {
        return;
    }
    Run.Links = &Graph->Links;
    Run.DeltaTime = DeltaTime;
    Run.Elapsed += DeltaTime;
    for (int32 Count = 0; Count < MostSteps; ++Count)
    {
        const FSandboxStepNode* const Node = Graph->Nodes.FindByPredicate([this](const FSandboxStepNode& Each)
        {
            return Each.Id == Run.Node;
        });
        const FSandboxStep* const Step = Node != nullptr ? Node->Value.Get() : nullptr;
        const FStringView Exit = Step != nullptr ? Step->Run(Run) : FStringView();
        if (Exit.IsEmpty())
        {
            return;
        }

        // The link that starts at this pin leads to the next step
        const FGraphLink* const Link = Graph->Links.FindByPredicate([this, Exit](const FGraphLink& Each)
        {
            return Each.From == Run.Node && Each.Out == Exit;
        });
        Run.Node = Link != nullptr ? Link->To : FString();
        Run.Elapsed = 0.0f;
        Run.DeltaTime = 0.0f;
    }
}
