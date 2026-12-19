#pragma once

#include "Assets/FAssetsAssetTypes.h"
#include "Assets/Library/FAssetFile.h"
#include "Assets/MAssetRegistry.h"
#include "Assets/MAssetTypes.h"
#include "Components/MComponentRegistry.h"
#include "DataFiles/Library/FDataFiles.h"
#include "DataFiles/MDataLibrary.h"
#include "FileSystem/Library/FFileSystem.h"
#include "FileSystem/Library/FPath.h"
#include "Misc/Library/FSystem.h"
#include "World/MSession.h"

// An item of a game, as a data file holds it
struct FDataTestItem final
{
    /** What it costs */
    MPROPERTY(EditAnywhere)
    int32 Price = 10;

    /** Its names */
    MPROPERTY(EditAnywhere)
    TArray<FString> Names;
};
