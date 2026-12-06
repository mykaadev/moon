#pragma once

#include "Assets/FAssetId.h"
#include "CoreMinimal.h"
#include "Flipbooks/Data/FFlipbook.h"

// The project's flipbooks: each is read once from its file and kept until the file changes.
// The application owns it and forgets the changed ones every frame
//
//     MFlipbookLibrary Flipbooks(Registry);
//     if (const FFlipbook* const Walk = Flipbooks.Find(WalkId)) { ... Walk->FrameSize ... }
class MFlipbookLibrary final
{
public: // Functions
    /** A library that finds flipbook files through InAssets */
    explicit MFlipbookLibrary(const class MAssetRegistry& InAssets);

    MFlipbookLibrary(const MFlipbookLibrary&) = delete;
    MFlipbookLibrary& operator=(const MFlipbookLibrary&) = delete;

    /** The flipbook Id, read once and kept until its file changes; null, after logging why, when it cannot be read */
    [[nodiscard]] const FFlipbook* Find(FAssetId Id);

    /** Forgets the flipbooks whose files changed, as the registry found them in this frame, so they are read again */
    void ForgetChanged();

private: // Variables
    /** Finds the flipbooks' files */
    const class MAssetRegistry& Assets;

    /** Read flipbooks, by asset; unset for one that cannot be read, so it is not read again each frame */
    TMap<FAssetId, TOptional<FFlipbook>> Flipbooks;
};
