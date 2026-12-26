#pragma once

#include "Assets/Types/FAssetId.h"
#include "Core/CoreMinimal.h"

// One object of a document that differs from its file
struct FSceneBackupObject final
{
    /** The object's id */
    MPROPERTY()
    FString Id;

    /** Its text, or empty when it was deleted */
    MPROPERTY()
    FString Text;
};

// The unsaved objects of one document, kept apart from its files
struct FSceneBackup final
{
    /** The scene or prefab; invalid for a scene without a file */
    MPROPERTY()
    FAssetId Asset;

    /** The document's name */
    MPROPERTY()
    FString Name;

    /** The objects that differ from their files */
    MPROPERTY()
    TArray<FSceneBackupObject> Objects;
};
