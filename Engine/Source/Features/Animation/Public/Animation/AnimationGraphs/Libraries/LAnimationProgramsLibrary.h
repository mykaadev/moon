#pragma once

#include "Animation/AnimationGraphs/Types/FAnimationProgram.h"
#include "Core/CoreMinimal.h"

// Makes animation graphs ready to run
class LAnimationProgramsLibrary final
{
public: // Functions
    LAnimationProgramsLibrary() = delete;

    /** The program of Graph. Types has the components that its values follow; without it they follow nothing */
    [[nodiscard]] static TSharedPtr<FAnimationProgram> Make(const FAnimationGraph& Graph, const class MComponentRegistry* Types);

    /** The state named Name, by its place in Program, or IndexNone */
    [[nodiscard]] static int32 FindState(const FAnimationProgram& Program, FStringView Name);

    /** The slot named Name, by its place in the slots of Program, or IndexNone */
    [[nodiscard]] static int32 FindSlot(const FAnimationProgram& Program, FStringView Name);

    /** The nodes with a name that a Use Result in the node at Holder can use, by their places: those on the levels above, the nearest in front */
    [[nodiscard]] static TArray<int32> FindResults(const FAnimationProgram& Program, int32 Holder);

private: // Functions
    /** The id of the node that the part Id lies in, through groups; empty for the top */
    [[nodiscard]] static FString FindHolder(const FAnimationGraph& Graph, FStringView Id);

    /** Adds the nodes that lie in the node Holder, or at the top for an empty one, each with those that lie in it. HolderIds has the holder of each node */
    static void AddLevel(FAnimationProgram& Program, const TArray<FString>& HolderIds, FStringView HolderId, int32 Holder);
};
