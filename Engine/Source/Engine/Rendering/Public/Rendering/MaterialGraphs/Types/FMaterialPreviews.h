#pragma once

#include "Rendering/MaterialGraphs/Types/MaterialGraphTypes.h"

// Small pictures of what the nodes of a graph give, as one surface: each node has a cell of a grid on its texture
struct FMaterialPreviews final
{
public: // Constants
    /** How many cells lie side by side */
    static constexpr int32 Columns = 8;

public: // Functions
    /** How many rows of cells there are */
    [[nodiscard]] int32 GetRows() const { return (Nodes.Num() + Columns - 1) / Columns; }

public: // Variables
    /** The surface, which shows what the nodes give as its color */
    FMaterialCode Code;

    /** The ids of the nodes, in the order of their cells */
    TArray<FString> Nodes;

    /** True when one of them changes with the time */
    bool bMoves = false;
};
