#pragma once

#include "AnimationSets/Data/FAnimationSet.h"
#include "CoreMinimal.h"
#include "Flipbooks/MFlipbookLibrary.h"
#include "World/MSubsystem.h"

// The project's animation sets, each with all that it takes from its base, kept until a file changes
class MAnimationSets final : public MSubsystem
{
public: // Functions
    /** Registers it with Types as a subsystem of the session, run before each frame draws */
    static void RegisterSubsystem(class MComponentRegistry& Types);

    /** Finds the session's files and flipbooks */
    void Initialize(class MSession& Session) override;

    /** Forgets the sets when a file changed, so they are read again */
    void OnFrame(float DeltaTime) override;

    /** The set Id, with all that it takes from its base; null when it cannot be read. It stays until the frame ends */
    [[nodiscard]] const FAnimationSet* FindSet(FAssetId Id);

    /** The flipbook Id, or null when it cannot be read */
    [[nodiscard]] const FFlipbook* FindFlipbook(FAssetId Id) { return Id.IsValid() ? Flipbooks->FindFlipbook(Id) : nullptr; }

    /** How long a round of Sequence takes, in seconds: as long as its first flipbook. 0 when it has none */
    [[nodiscard]] float GetLength(const FAnimationSequence& Sequence);

    /** A number that grows each time the sets are forgotten */
    [[nodiscard]] uint64 GetForgetCount() const { return ForgetCount; }

private: // Functions
    /** The set Id with its bases; Below holds the sets that it is a base of. Null when it cannot be read */
    [[nodiscard]] TUniquePtr<FAnimationSet> Read(FAssetId Id, TArray<FAssetId>& Below);

private: // Variables
    /** Finds the files that changed */
    const class MAssetRegistry* Assets = nullptr;

    /** Reads the files */
    class MDataLibrary* Files = nullptr;

    /** Reads the flipbooks */
    MFlipbookLibrary* Flipbooks = nullptr;

    /** The sets that were read, by asset; null for one that cannot be read */
    TMap<FAssetId, TUniquePtr<FAnimationSet>> Sets;

    /** How many times the sets were forgotten */
    uint64 ForgetCount = 0;
};
