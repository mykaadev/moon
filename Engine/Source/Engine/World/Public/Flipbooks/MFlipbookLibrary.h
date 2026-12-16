#pragma once

#include "Assets/FAssetId.h"
#include "CoreMinimal.h"
#include "Flipbooks/Data/FFlipbook.h"
#include "World/MSubsystem.h"

// The project's flipbooks: each is read once from its file and kept until the file changes. A
// subsystem of the session, which forgets the changed ones before each frame draws
//
//     MFlipbookLibrary& Flipbooks = Session.GetSubsystem<MFlipbookLibrary>();
//     if (const FFlipbook* const Walk = Flipbooks.FindFlipbook(WalkId)) { ... Walk->FrameSize ... }
class MFlipbookLibrary final : public MSubsystem
{
public: // Functions
    /** Registers the library with Types as a subsystem of the session, run before each frame draws */
    static void RegisterSubsystem(class MComponentRegistry& Types);

    /** Finds the session's asset registry, which holds the flipbook files */
    void Initialize(class MSession& Session) override;

    /** Forgets the flipbooks whose files changed, as the registry found them in this frame, so they are read again */
    void OnFrame(float DeltaTime) override;

    /** The flipbook Id, read once and kept until its file changes; null, after logging why, when it cannot be read */
    [[nodiscard]] const FFlipbook* FindFlipbook(FAssetId Id);

private: // Variables
    /** Finds the flipbooks' files */
    const class MAssetRegistry* Assets = nullptr;

    /** Read flipbooks, by asset; unset for one that cannot be read, so it is not read again each frame */
    TMap<FAssetId, TOptional<FFlipbook>> Flipbooks;
};
