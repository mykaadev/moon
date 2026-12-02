#pragma once

#include "Assets/AssetsTypes.h"
#include "CoreMinimal.h"

// Names and file extensions of the asset types
class FAssetTypes final
{
public: // Functions
    FAssetTypes() = delete;

    /** The name of Type, as written in .meta files: "Texture", "Font", "Data", "InputActions", "Scene", "Prefab", "Sound", "Widget", "Style" or "Flipbook" */
    [[nodiscard]] static FStringView GetName(EAssetType Type);

    /** The type with the name Name, compared without regard to case. Empty for an unknown name */
    [[nodiscard]] static TOptional<EAssetType> FromName(FStringView Name);

    /** The type of a source file with the extension Extension (without the dot). Empty for files that are not assets */
    [[nodiscard]] static TOptional<EAssetType> FromFileExtension(FStringView Extension);
};
