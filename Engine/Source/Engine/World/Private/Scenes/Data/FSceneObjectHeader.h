#pragma once

#include "CoreMinimal.h"

// The [Object] table of an object file
struct FSceneObjectHeader final
{
    /** The entity's lasting id */
    MPROPERTY()
    FString Id{};

    /** The entity's name */
    MPROPERTY()
    FString Name{};

    /** The version of the format the file was written in */
    MPROPERTY()
    int32 Format = 0;

    /** The parent's id, or empty */
    MPROPERTY()
    FString Parent{};

    /** The Outliner folder, or empty */
    MPROPERTY()
    FString Folder{};

    /** False for an entity that is switched off */
    MPROPERTY()
    bool bActive = true;

    /** For an instance's root, the prefab or the scene it is an instance of; else empty */
    MPROPERTY()
    FString Prefab{};
};

// What an instance changed on one of its entities besides components, in its Overrides table
struct FSceneOverrideHeader final
{
    /** The entity's name */
    MPROPERTY()
    FString Name{};

    /** False for an entity that is switched off */
    MPROPERTY()
    bool bActive = true;
};
