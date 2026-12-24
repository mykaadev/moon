#pragma once

#include "Assets/FAssetId.h"
#include "Blueprints/Data/FAnimationProgram.h"
#include "CoreMinimal.h"
#include "World/MSubsystem.h"

// The project's animation blueprints, ready to run, each kept until its file changes
class MAnimationBlueprints final : public MSubsystem
{
public: // Functions
    /** Registers it with Types as a subsystem of the session, run before each frame draws */
    static void RegisterSubsystem(class MComponentRegistry& Types);

    /** Finds the session's files */
    void Initialize(class MSession& Session) override;

    /** Forgets the blueprints whose files changed, so they are read again */
    void OnFrame(float DeltaTime) override;

    /** The program of the blueprint Id, with the components of Types for its values to follow; null when it cannot be read */
    [[nodiscard]] TSharedPtr<const FAnimationProgram> Find(FAssetId Id, const MComponentRegistry* Types);

private: // Variables
    /** Finds the files that changed */
    const class MAssetRegistry* Assets = nullptr;

    /** Reads the files */
    class MDataLibrary* Files = nullptr;

    /** The programs that were made, by asset; null for a file that cannot be read */
    TMap<FAssetId, TSharedPtr<const FAnimationProgram>> Programs;
};
