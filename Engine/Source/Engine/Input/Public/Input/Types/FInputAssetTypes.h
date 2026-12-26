#pragma once

#include "Core/CoreMinimal.h"
#include "Core/Strings/Types/FName.h"

class MAssetTypeRegistry;

// The names of the asset types the input owns, as asset files write them
struct FInputAssetTypes final
{
public: // Functions
    FInputAssetTypes() = delete;

    /** Registers input actions in AssetTypes */
    static void Register(MAssetTypeRegistry& AssetTypes);

public: // Variables
    /** Input contexts, actions and bindings: .input */
    static constexpr FName InputActions = FName("InputActions");
};
