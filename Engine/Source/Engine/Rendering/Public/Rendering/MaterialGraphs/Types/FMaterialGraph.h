#pragma once

#include "Core/CoreMinimal.h"
#include "Rendering/MaterialGraphs/Types/FMaterialNode.h"

// A node of a graph in a file
struct FMaterialGraphNode final : public FGraphNode
{
    MPROPERTY(EditAnywhere)
    TAnyOf<FMaterialNode> Value;
};

// How a surface looks, made of nodes. Materials name it, and change its named values
struct MSTRUCT(DisplayName("Material Graph"), Tooltip("How a surface looks, made of nodes")) FMaterialGraph final
{
public: // Constants
    /** The type of its assets */
    static constexpr FName AssetType = FName("MaterialGraph");

public: // Functions
    /** A graph with a surface of one color, for a new file */
    [[nodiscard]] static FMaterialGraph MakeNew();

    /** True when what passes through a pin of the type Out fits one of the type In */
    [[nodiscard]] static bool CanJoin(FName Out, FName In);

    /** Finds everything that keeps the graph from being drawn */
    void Check(TArray<FGraphProblem>& Out) const;

public: // Variables
    MPROPERTY()
    TArray<FMaterialGraphNode> Nodes;

    MPROPERTY()
    TArray<FGraphLink> Links;

    MPROPERTY()
    TArray<FGraphComment> Comments;

    MPROPERTY()
    TArray<FGraphGroup> Groups;
};
