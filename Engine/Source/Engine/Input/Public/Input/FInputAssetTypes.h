#pragma once

#include "CoreMinimal.h"
#include "Strings/FName.h"

class MAssetTypes;

// The names of the asset types the input owns, as .meta files write them
struct FInputAssetTypes final
{
public: // Functions
    FInputAssetTypes() = delete;

    /** Registers input actions in AssetTypes */
    static void Register(MAssetTypes& AssetTypes);

public: // Variables
    /** Input contexts, actions and bindings: .input */
    static constexpr FName InputActions = FName("InputActions");
};
