#pragma once

#include "Assets/Types/FAssetId.h"
#include "Core/CoreMinimal.h"
#include "EditorFramework/AssetEditors/Types/FAssetFieldsData.h"
#include "EditorFramework/EditorRegistries/Types/EditorRegistriesTypes.h"
#include "EditorFramework/Properties/Objects/MMixedValues.h"
#include "EditorFramework/Properties/Types/PropertiesTypes.h"

// One asset that is edited together with others
struct FSharedAsset final
{
    /** The asset */
    FAssetId Id;

    /** Its values, with a change that is being made */
    FAssetValues Values;
};

// The assets whose values are of one struct; the fields show the last one, and a change goes to all
struct FSharedGroup final
{
    /** What the values are, such as "Material" */
    FString Name;

    /** The assets, the one the fields show last */
    TArray<FSharedAsset> Assets;

    /** The values that differ between the assets */
    TSharedPtr<MMixedValues> Mixed;
};

// The state of the Shared Properties window. Its library writes it; its view reads it to draw
struct FSharedPropertiesData final
{
    /** The assets that were chosen */
    TArray<FAssetId> Assets;

    /** Their values, one group for each struct */
    TArray<FSharedGroup> Groups;

    /** The first line, such as "12 assets" */
    FString Title;

    /** The names of the assets, one per line */
    FString Names;

    /** How many assets have no fields here; empty when all have some */
    FString LeftOut;

    /** Why each of those has none, one per line */
    FString LeftOutReasons;

    /** The values changed while a group's grid drew, for the other assets */
    TArray<FPropertyChange> ChangedNow;

    /** The paths whose "Multiple Values" was clicked or that were changed here, each after its group's name */
    TArray<FString> Revealed;

    /** The group with a change that its files do not have yet, or IndexNone */
    int32 Changed = IndexNone;

    /** The registry's change count when the window last looked for changed files */
    uint64 SeenChanges = 0;

    /** The search and the folded groups */
    FAssetFieldsData Fields;
};
