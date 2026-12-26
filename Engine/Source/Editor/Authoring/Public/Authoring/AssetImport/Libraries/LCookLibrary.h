#pragma once

#include "Assets/Images/Types/FImage.h"
#include "Core/CoreMinimal.h"

// Cooks models into BC7 data files named by key, skipping up-to-date ones
class LCookLibrary final
{
public: // Types
    /** What cooking one model did */
    struct FReport final
    {
        /** The model's file */
        FString SourcePath;

        /** The size of the model's file, in bytes */
        int64 SourceBytes = 0;

        /** The size of its cooked files, in bytes */
        int64 CookedBytes = 0;

        /** How many clusters its mesh was cut into; 0 when it draws whole or was up to date */
        int32 Clusters = 0;

        /** True when its cooked files were already there and whole, so nothing was done */
        bool bUpToDate = false;

        /** How long it took, in milliseconds */
        double Milliseconds = 0.0;
    };

public: // Functions
    LCookLibrary() = delete;

    /** Cooks the model at SourcePath into Directory on Jobs' workers */
    [[nodiscard]] static TResult<FReport> CookModel(
        FStringView SourcePath, FStringView Directory, class MJobSystem& Jobs);

    /** Encodes Image as BC7 blocks, perceptual for sRGB and plain for data */
    [[nodiscard]] static TResult<FImage> EncodeBc7(const FImage& Image, class MJobSystem& Jobs);

    /** One line about Report, for people: its name, sizes, whether it was up to date and its time */
    [[nodiscard]] static FString Describe(const FReport& Report);

private: // Functions
    /** True when the files at MeshPath and ImagesPath both read back whole for Key */
    [[nodiscard]] static bool IsUpToDate(FStringView MeshPath, FStringView ImagesPath, uint64 Key);

    /** Compresses each RGBA image of a model read from SourcePath to BC7 in place */
    [[nodiscard]] static TResult<void> CompressImages(
        TArray<FImage>& Images, FStringView SourcePath, class MJobSystem& Jobs);

    /** Compresses one size of an image, Width by Height RGBA pixels, into BC7 blocks */
    static void EncodeMip(const uint8* Pixels, int32 Width, int32 Height, uint8* Blocks,
        const struct bc7enc_compress_block_params& Params, class MJobSystem& Jobs);
};
