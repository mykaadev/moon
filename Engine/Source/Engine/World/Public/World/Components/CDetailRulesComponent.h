#pragma once

#include "Core/CoreMinimal.h"

// Says how much detail the entity's mesh and its shadow need, in place of the rules that the engine picks for it
struct MSTRUCT(DisplayName("Detail Rules")) CDetailRulesComponent final
{
    /** The name of the rules, as a module registered them; empty for those that fit the mesh */
    MPROPERTY(EditAnywhere, Options("DetailRules"), Tooltip("Which rules say how much detail its mesh and its shadow need, such as Foliage. Empty for those that fit it"))
    FString Rules;
};
