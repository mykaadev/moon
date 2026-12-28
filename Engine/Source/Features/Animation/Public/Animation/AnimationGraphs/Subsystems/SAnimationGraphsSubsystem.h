#pragma once

#include "Animation/AnimationGraphs/Types/FAnimationProgram.h"
#include "Assets/Types/TAssetStore.h"
#include "Core/CoreMinimal.h"
#include "World/Subsystems/SSubsystem.h"

// The project's animation graphs, ready to run, each kept until its file changes
class SAnimationGraphsSubsystem final : public SSubsystem
{
public: // Functions
    /** Registers it with Types as a subsystem of the session */
    static void RegisterSubsystem(class MComponentRegistry& Types);

    /** Finds the session's files */
    void Initialize(class MSession& Session) override;

    /** The program of the graph Id, with the components of Types for its values to follow; null when it cannot be read. Without Types they follow nothing, until a call that has them */
    [[nodiscard]] TSharedPtr<const FAnimationProgram> Find(FAssetId Id, const MComponentRegistry* Types);

private: // Types
    // A program that was made
    struct FMade final
    {
        /** The program; null for a file that cannot be read */
        TSharedPtr<const FAnimationProgram> Program;

        /** False when it was made without the types of components */
        bool bTypes = false;
    };

private: // Variables
    /** Finds the files that changed */
    const MAssetRegistry* Assets = nullptr;

    /** Reads the files */
    class SDataLibrarySubsystem* Files = nullptr;

    /** The programs that were made, by asset */
    TAssetStore<FMade> Programs;
};
