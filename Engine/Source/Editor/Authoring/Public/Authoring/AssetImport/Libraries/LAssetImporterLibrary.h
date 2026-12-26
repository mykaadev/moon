#pragma once

#include "Core/CoreMinimal.h"

class MAssetTypeRegistry;

// Turns each content file of a registered type into an asset file
class LAssetImporterLibrary final
{
public: // Functions
    LAssetImporterLibrary() = delete;

    /** Takes back a crashed change, then imports new files; a .gltf with its data in other files stays with those, and a file that another program holds waits */
    static TResult<int32> ImportNewFiles(FStringView ContentDirectory, const MAssetTypeRegistry& AssetTypes);

private: // Functions
    /** The .gltf files of Files that cannot be one asset file, and the files they name, in lowercase */
    [[nodiscard]] static TResult<TArray<FString>> FindSplitModels(TArrayView<const FString> Files);

    /** The files that the .gltf file File with the text Text names, in lowercase */
    [[nodiscard]] static TArray<FString> FindNamedFiles(FStringView File, FStringView Text);

    /** The path of the file that Uri names from Folder */
    [[nodiscard]] static FString FindUri(FStringView Folder, FStringView Uri);

    /** Uri with its escaped characters, such as %20 for a space, made plain */
    [[nodiscard]] static FString DecodeUri(FStringView Uri);
};
