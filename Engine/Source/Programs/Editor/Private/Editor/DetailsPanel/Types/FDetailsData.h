#pragma once

#include "Core/CoreMinimal.h"
#include "Editor/Common/Types/FEntityEdit.h"
#include "Editor/DetailsPanel/Types/DetailsPanelTypes.h"
#include "EditorFramework/Properties/Types/PropertiesTypes.h"
#include "UI/Types/UITypes.h"
#include "World/Objects/MWorld.h"
#include "World/Prefabs/Objects/MPrefabValues.h"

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
    TArray<FEntity> EditOthers;

    /** The paths whose "Multiple Values" was clicked */
    TArray<FString> RevealedPaths;

    /** The selection the revealed paths belong to */
    TArray<FEntity> RevealedFor;

    /** What the prefab gives the shown entity, which its properties compare with while they draw; null for no instance */
    TSharedPtr<MPrefabValues> PrefabValues;

    /** The values changed while the current component's grid drew, for other entities */
    TArray<FPropertyChange> ChangedNow;

    /** The entity whose property label was right-clicked */
    FEntity ContextEntity;

    /** The path of the right-clicked property */
    FString ContextPath;

    /** True when the property menu opens next */
    bool bOpenPropertyMenu = false;

    /** True when the menu of components to add opens next */
    bool bOpenAddMenu = false;
};
