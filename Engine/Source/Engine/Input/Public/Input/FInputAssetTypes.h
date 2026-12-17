#pragma once

#include "CoreMinimal.h"
#include "Strings/FName.h"

class MAssetTypes;

// The types of asset that the input owns: their names, as .meta files write them
//
//     const TArray<FAssetEntry> Found = Registry.GetEntries(FInputAssetTypes::InputActions);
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
