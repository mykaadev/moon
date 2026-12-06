#pragma once

#include "CoreMinimal.h"
#include "Images/Data/FImage.h"

// Cooks models: reads each .glb as loading would, compresses its images into the GPU's BC7
// blocks, and writes both to the cooked data folder, named by the model's key, where loads find
// them. A model whose files are already there for its key is skipped, so cooking again after a
// change does only what changed. Only the authoring tools cook; games read the files as they are
//
//     MJobSystem Jobs(MJobSystem::GetDefaultWorkerCount());
//     TResult<TArray<FCook::FReport>> Cooked = FCook::CookProject(Registry, Jobs);
class FCook final
{
public: // Types
    /** What cooking one model did */
    struct FReport final
    {
        /** The model's file */
        FString SourcePath{};

        /** The size of the model's file, in bytes */
        int64 SourceBytes = 0;

        /** The size of its cooked files, in bytes */
        int64 CookedBytes = 0;

        /** True when its cooked files were already there, so nothing was done */
        bool bWasCooked = false;

        /** How long it took, in milliseconds */
        double Milliseconds = 0.0;
    };

public: // Functions
    FCook() = delete;

    /** Cooks the model at SourcePath into Directory, encoding on Jobs' workers; fails when it cannot be read or written */
    [[nodiscard]] static TResult<FReport> CookModel(FStringView SourcePath, FStringView Directory, class MJobSystem& Jobs);

    /** Cooks every model of Assets that can be cooked into the project's cooked data folder; fails at the first that cannot be cooked */
    [[nodiscard]] static TResult<TArray<FReport>> CookProject(const class MAssetRegistry& Assets, class MJobSystem& Jobs);

    /** Image, RGBA with any smaller sizes, as BC7 blocks: perceptual for sRGB colors, plain for data; fails for an image already in blocks */
    [[nodiscard]] static TResult<FImage> EncodeBc7(const FImage& Image, class MJobSystem& Jobs);

    /** One line about Report, for people: its name, sizes, whether it was already cooked and its time */
    [[nodiscard]] static FString Describe(const FReport& Report);
};
