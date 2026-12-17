#pragma once

#include "Common/Data/FEntityEdit.h"
#include "CoreMinimal.h"
#include "DetailsPanel/DetailsPanelTypes.h"
#include "Properties/PropertiesTypes.h"
#include "UI/UITypes.h"
#include "World/MWorld.h"

// Details' state
struct FDetailsData final
{
    /** The property search */
    FString Search;

    /** The components that are folded, by their keys */
    TArray<FString> Folded;

    /** The edit that is open while a field is held */
    TOptional<FEntityEdit> Edit;

    /** While several entities are edited together, the ones besides the primary */
    TArray<MEntity> EditOthers;

    /** The paths whose "Multiple Values" was clicked */
    TArray<FString> RevealedPaths;

    /** The selection the revealed paths belong to */
    TArray<MEntity> RevealedFor;

    /** The values changed while the current component's grid drew, for other entities */
    TArray<FDetailsChangedValue> ChangedNow;

    /** The entity whose property label was right-clicked */
    MEntity ContextEntity;

    /** The path of the right-clicked property */
    FString ContextPath;

    /** True when the property menu opens next */
    bool bOpenPropertyMenu = false;

    /** True when the menu of components to add opens next */
    bool bOpenAddMenu = false;
};
