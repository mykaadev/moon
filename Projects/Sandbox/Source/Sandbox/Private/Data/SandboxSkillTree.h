#pragma once

#include "Graphs/GraphKindTypes.h"
#include "Reflection/TAnyOf.h"

// A skill that a hero can learn: a node of a skill tree. Each struct that derives from it is one more type of node
struct MSTRUCT(Kind, DisplayName("Skill")) FSandboxSkill : public FGraphValue
{
    /** The name that players read */
    MPROPERTY(EditAnywhere, Localized("Skills"))
    FString Title;

    /** How many points it costs */
    MPROPERTY(EditAnywhere, ClampMin(0))
    int32 Cost = 1;

    void Describe(FGraphNodeDesc& Out) const override
    {
        Out.Title = Title.IsEmpty() ? Out.Title : Title;
        Out.Summary = FString::Format("{} {}", Cost, Cost == 1 ? "point" : "points");
        Out.AddInput("Needs", "Skill", true).Hue = EUIHue::Gold;
        Out.AddOutput("Opens", "Skill").Hue = EUIHue::Gold;
    }
};

// A skill that always works
struct MSTRUCT(DisplayName("Passive Skill"), Tooltip("Always works once the hero has it")) FSandboxPassiveSkill final : public FSandboxSkill
{
    /** The health it adds */
    MPROPERTY(EditAnywhere, ClampMin(0))
    float Health = 10.0f;

    void Describe(FGraphNodeDesc& Out) const override
    {
        FSandboxSkill::Describe(Out);
        Out.Icon = EUIIcon::Lock;
        Out.Hue = EUIHue::Green;
    }
};

// A skill that the player uses
struct MSTRUCT(DisplayName("Active Skill"), Tooltip("The player uses it, and waits before the next time")) FSandboxActiveSkill final : public FSandboxSkill
{
    /** The wait before it works again */
    MPROPERTY(EditAnywhere, ClampMin(0), Units("s"))
    float Cooldown = 5.0f;

    void Describe(FGraphNodeDesc& Out) const override
    {
        FSandboxSkill::Describe(Out);
        Out.Icon = EUIIcon::Play;
        Out.Hue = EUIHue::Orange;
        if (Cooldown <= 0.0f)
        {
            Out.Problems.Add("has no cooldown, so the player can use it all the time");
        }
    }
};

// A skill in a tree
struct FSandboxSkillNode final : public FGraphNode
{
    MPROPERTY(EditAnywhere)
    TAnyOf<FSandboxSkill> Value;
};

// The skills of a hero, and which ones open which
struct MSTRUCT(DisplayName("Skill Tree"), Tooltip("the skills that a hero can learn")) FSandboxSkillTree final
{
    MPROPERTY()
    TArray<FSandboxSkillNode> Nodes;

    MPROPERTY()
    TArray<FGraphLink> Links;

    MPROPERTY()
    TArray<FGraphComment> Comments;

    MPROPERTY()
    TArray<FGraphGroup> Groups;

    /** The points that a new hero has */
    MPROPERTY(EditAnywhere, ClampMin(0))
    int32 StartPoints = 3;

    /** A new hero must be able to learn something */
    void Check(TArray<FGraphProblem>& Out) const;
};
