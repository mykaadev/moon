#pragma once

#include "CoreMinimal.h"
#include "Strings/FName.h"

class MAssetKinds;

// The kinds of asset that the input owns: their names, as .meta files write them
//
//     const TArray<FAssetEntry> Found = Registry.GetEntries(FInputAssetKinds::InputActions);
struct FInputAssetKinds final
{
public: // Functions
    FInputAssetKinds() = delete;

    /** Registers input actions in Kinds */
    static void Register(MAssetKinds& Kinds);

public: // Variables
    /** Input contexts, actions and bindings: .input */
    static constexpr FName InputActions{"InputActions"};
};
