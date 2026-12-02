#pragma once

#include "CoreMinimal.h"
#include "Rendering/Data/FImage.h"

// Reads image files into FImage. Safe on any thread, so loading can decode on workers
class FImageFile final
{
public: // Functions
    FImageFile() = delete;

    /** Decodes the PNG file at FilePath */
    [[nodiscard]] static TResult<FImage> LoadPng(FStringView FilePath);
};
