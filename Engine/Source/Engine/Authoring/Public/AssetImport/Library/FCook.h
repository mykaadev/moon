#pragma once

#include "CoreMinimal.h"
#include "Images/Data/FImage.h"

// Cooks models: reads each .glb as loading would, compresses its images into the GPU's BC7
// blocks, and writes both to the cooked data folder, named by the model's key, where loads find
// them. A model whose files are already there for its key, and read back whole, is skipped, so
// cooking again after a change does only what changed. Only the authoring tools cook; games read
// the files as they are
//
//     MJobSystem Jobs(MJobSystem::GetDefaultWorkerCount());
//     TResult<FCook::FReport> Cooked =
//         FCook::CookModel("Content/Rover.glb", FCookedFile::GetDirectory("Content"), Jobs);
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

        /** True when its cooked files were already there and whole, so nothing was done */
        bool bUpToDate = false;

        /** How long it took, in milliseconds */
        double Milliseconds = 0.0;
    };

public: // Functions
    FCook() = delete;

    /** Cooks the model at SourcePath into Directory, encoding on Jobs' workers; fails when it cannot be read or
     *  written */
    [[nodiscard]] static TResult<FReport> CookModel(
        FStringView SourcePath, FStringView Directory, class MJobSystem& Jobs);

    /** Image, RGBA with any smaller sizes, as BC7 blocks: perceptual for sRGB colors, plain for data; fails for an
     *  image already in blocks */
    [[nodiscard]] static TResult<FImage> EncodeBc7(const FImage& Image, class MJobSystem& Jobs);

    /** One line about Report, for people: its name, sizes, whether it was up to date and its time */
    [[nodiscard]] static FString Describe(const FReport& Report);

private: // Functions
    /** True when the files at MeshPath and ImagesPath both read back whole for Key */
    [[nodiscard]] static bool IsUpToDate(FStringView MeshPath, FStringView ImagesPath, uint64 Key);

    /** Compresses each RGBA image of a model read from SourcePath to BC7 in place */
    [[nodiscard]] static TResult<void> CompressImages(
        TArray<FImage>& Images, FStringView SourcePath, class MJobSystem& Jobs);

    /** Writes the cooked mesh and images files, making their folder first */
    [[nodiscard]] static TResult<void> WriteFiles(
        FStringView MeshPath, TArrayView<const uint8> MeshBytes, FStringView ImagesPath,
        TArrayView<const uint8> ImageBytes);

    /** Compresses one size of an image, Width by Height RGBA pixels, into BC7 blocks */
    static void EncodeMip(const uint8* Pixels, int32 Width, int32 Height, uint8* Blocks,
        const struct bc7enc_compress_block_params& Params, class MJobSystem& Jobs);
};
