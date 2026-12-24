#pragma once

#include "Blueprints/Data/FAnimationBlueprint.h"
#include "Components/Data/FEntityProperty.h"
#include "CoreMinimal.h"

// A node that gives something to an input of another one
struct FAnimationProgramInput final
{
    /** The name of the input */
    FString Pin;

    /** The node that gives it, by its place in the program */
    int32 Node = IndexNone;
};

// A node of a program
struct FAnimationProgramNode final
{
    /** What it does */
    const FAnimationNode* Value = nullptr;

    /** Its id in the file */
    FString Id;

    /** The name of a state, a machine or a conduit */
    FString Name;

    /** The node that it lies in, by its place, or IndexNone at the top */
    int32 Holder = IndexNone;

    /** The place after the last node that lies in it; these come right after it */
    int32 End = 0;

    /** The Result that lies in a state, and the Entry that lies in a machine; IndexNone for none */
    int32 Result = IndexNone;
    int32 Entry = IndexNone;

    /** True for a machine, a state and a conduit */
    bool bMachine = false;
    bool bState = false;
    const struct FConduitNode* Conduit = nullptr;

    /** What gives its inputs */
    TArray<FAnimationProgramInput> Inputs;

    /** The arrows that start at it, the first to try in front. For a machine, those of its Any State nodes */
    TArray<int32> Arrows;
};

// An arrow of a program
struct FAnimationProgramArrow final
{
    /** Its values */
    const FAnimationArrow* Value = nullptr;

    /** The nodes that it joins, by their places */
    int32 From = IndexNone;
    int32 To = IndexNone;
};

// An animation blueprint made ready to run: everything is found by its place
struct FAnimationProgram final
{
    FAnimationProgram() = default;
    FAnimationProgram(const FAnimationProgram&) = delete;
    FAnimationProgram& operator=(const FAnimationProgram&) = delete;

    /** The blueprint, which holds the values of the nodes and the arrows */
    FAnimationBlueprint Source;

    /** Its nodes, each before those that lie in it */
    TArray<FAnimationProgramNode> Nodes;

    /** Its arrows */
    TArray<FAnimationProgramArrow> Arrows;

    /** The Result at the top, by its place, or IndexNone */
    int32 Result = IndexNone;

    /** The property that each value of the blueprint follows; not set for one that follows none */
    TArray<TOptional<FEntityProperty>> Followed;
};
