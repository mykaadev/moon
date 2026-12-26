#pragma once

#include "Assets/Types/FAssetId.h"
#include "Core/CoreMinimal.h"
#include "World/Flipbooks/Types/FFlipbook.h"
#include "World/Subsystems/SSubsystem.h"

// The project's flipbooks, each read once from its file and kept until the file changes
class SFlipbookLibrarySubsystem final : public SSubsystem
{
public: // Functions
    /** Registers the library with Types as a subsystem of the session, run before each frame draws */
    static void RegisterSubsystem(class MComponentRegistry& Types);

    /** Finds the session's asset registry, which holds the flipbook files */
    void Initialize(class MSession& Session) override;

    /** Forgets the flipbooks whose files changed, so they are read again */
    void OnFrame(float DeltaTime) override;

    /** The flipbook Id, read once and kept until its file changes; null if unreadable */
    [[nodiscard]] const FFlipbook* FindFlipbook(FAssetId Id);

private: // Variables
    /** Finds the flipbooks' files */
    const class MAssetRegistry* Assets = nullptr;

    /** Read flipbooks, by asset; unset for one that cannot be read, so it is not read again each frame */
    TMap<FAssetId, TOptional<FFlipbook>> Flipbooks;
};
