#pragma once

#include "CoreMinimal.h"

// Turns new content files into assets: each image, font, data, input or scene file without a
// .meta file gets one, with a new asset id. Files that already have a .meta file keep their
// id. The object files of a scene are part of the scene, and get none
//
//     TResult<int32> Created = FAssetImporter::ImportNewFiles(ContentDirectory);
class FAssetImporter final
{
public: // Functions
    FAssetImporter() = delete;

    /** Creates the missing .meta files in ContentDirectory and its subdirectories. Returns how many it created */
    static TResult<int32> ImportNewFiles(FStringView ContentDirectory);
};
