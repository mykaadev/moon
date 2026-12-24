#pragma once

#include "Blueprints/Data/FAnimationProgram.h"
#include "CoreMinimal.h"

// Makes animation blueprints ready to run
class FAnimationPrograms final
{
public: // Functions
    FAnimationPrograms() = delete;

    /** The program of Blueprint. Types has the components that its values follow; without it they follow nothing */
    [[nodiscard]] static TSharedPtr<FAnimationProgram> Make(const FAnimationBlueprint& Blueprint, const class MComponentRegistry* Types);

    /** The state named Name, by its place in Program, or IndexNone */
    [[nodiscard]] static int32 FindState(const FAnimationProgram& Program, FStringView Name);

private: // Functions
    /** The id of the node that the part Id lies in, through groups; empty for the top */
    [[nodiscard]] static FString FindHolder(const FAnimationBlueprint& Blueprint, FStringView Id);

    /** Adds the nodes that lie in the node Holder, or at the top for an empty one, each with those that lie in it. HolderIds has the holder of each node */
    static void AddLevel(FAnimationProgram& Program, const TArray<FString>& HolderIds, FStringView HolderId, int32 Holder);
};
