#include "Sandbox/Types/SandboxSkillTree.h"

void FSandboxSkillTree::Check(TArray<FGraphProblem>& Out) const
{
    // The skills that nothing opens are the ones to start with
    TMap<FString, bool> Opened;
    for (const FGraphLink& Link : Links)
    {
        Opened.Add(Link.To, true);
    }
    const bool bCanStart = Nodes.ContainsByPredicate([this, &Opened](const FSandboxSkillNode& Node)
    {
        const FSandboxSkill* const Skill = Node.Value.Get();
        return Skill != nullptr && !Opened.Contains(Node.Id) && Skill->Cost <= StartPoints;
    });
    if (!Nodes.IsEmpty() && !bCanStart)
    {
        Out.Add(FGraphProblem("", FString::Format("A new hero has {} points, which is not enough for a first skill", StartPoints)));
    }

    // A skill can be learned once all that it needs can be. What is left over waits for itself
    TMap<FString, bool> Learned;
    for (int32 Before = -1; Before != Learned.Num();)
    {
        Before = Learned.Num();
        for (const FSandboxSkillNode& Node : Nodes)
        {
            const bool bWaits = Links.ContainsByPredicate([&Node, &Learned](const FGraphLink& Link)
            {
                return Link.To == Node.Id && !Learned.Contains(Link.From);
            });
            if (!bWaits)
            {
                Learned.Add(Node.Id, true);
            }
        }
    }
    for (const FSandboxSkillNode& Node : Nodes)
    {
        const FSandboxSkill* const Skill = Node.Value.Get();
        if (Skill != nullptr && !Learned.Contains(Node.Id))
        {
            Out.Add(FGraphProblem(Node.Id, FString::Format("{} can never be learned, as the skills before it wait for each other", Skill->Title)));
        }
    }
}
