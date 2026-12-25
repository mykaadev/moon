#pragma once

#include "CoreMinimal.h"
#include "Commands/CommandsTypes.h"
#include "Meshes/Data/FMeshData.h"

struct FAnimationSet;

// Makes animation sets of models that have clips
class FModelSets final
{
public: // Functions
    FModelSets() = delete;

    /** The clips of Mesh, the model From, that no sequence of Set plays yet */
    [[nodiscard]] static TArray<FString> FindFreeClips(const FAnimationSet& Set, const FMeshData& Mesh, FAssetId From);

    /** Adds to Set a sequence for each of those clips, whose names are free in Set and in Merged, the same with its base. Gives how many */
    static int32 AddClips(FAnimationSet& Set, const FAnimationSet& Merged, const FMeshData& Mesh, FAssetId From);

    /** True when Clip ends as it begins, so that it can go round */
    [[nodiscard]] static bool IsRound(const FMeshClip& Clip);

    /** The command that makes a set of a model */
    [[nodiscard]] static FCommandDesc MakeCommand(class MEditorContext& Editor);

private: // Functions
    /** Makes a set beside the model that Arguments name, and opens it */
    [[nodiscard]] static TResult<FCommandResult> Make(MEditorContext& Editor, const class MCommandArguments& Arguments);
};
