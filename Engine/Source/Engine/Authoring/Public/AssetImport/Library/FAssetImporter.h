#pragma once

#include "CoreMinimal.h"

class MAssetTypes;

// Turns new content files into assets: each file of a registered type without a .meta file
// gets one, with a new asset id. Files that already have a .meta file keep their id. The
// object files of a scene are part of the scene, and get none
//
//     TResult<int32> Created = FAssetImporter::ImportNewFiles(ContentDirectory, AssetTypes);
class FAssetImporter final
{
public: // Functions
    FAssetImporter() = delete;

    /** Takes back a change of asset files that a crash cut off, then creates the missing .meta files in ContentDirectory and its subdirectories, for the files of a type in AssetTypes;
     *  logs each other extension once. Returns how many it created */
    static TResult<int32> ImportNewFiles(FStringView ContentDirectory, const MAssetTypes& AssetTypes);
};
