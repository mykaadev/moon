#pragma once

#include "Common/CommonTypes.h"
#include "CoreMinimal.h"
#include "DetailsPanel/DetailsPanelTypes.h"
#include "UI/UITypes.h"
#include "World/MWorld.h"

// Details' state
struct FDetailsData final
{
    /** The property search */
    FString Search{};

    /** True while only changed values show */
    bool bChangedOnly = false;

    /** The components that are folded, by their keys */
    TArray<FString> Folded{};

    /** The edit that is open while a field is held */
    TOptional<FDetailsEdit> Edit{};

    /** While several entities are edited together, the ones besides the primary, which an edit that begins takes in too */
    TArray<MEntity> EditOthers{};

    /** The paths whose "Multiple Values" was clicked */
    TArray<FString> RevealedPaths{};

    /** The selection the revealed paths belong to */
    TArray<MEntity> RevealedFor{};

    /** The paths changed while the current component's grid drew, which go to the other selected entities */
    TArray<FString> ChangedNow{};

    /** The entity whose property label was right-clicked */
    MEntity ContextEntity{};

    /** The path of the right-clicked property */
    FString ContextPath{};

    /** True when the property menu opens next */
    bool bOpenPropertyMenu = false;

    /** True when the menu of components to add opens next */
    bool bOpenAddMenu = false;

    /** The name typed for the selected folder */
    FString FolderName{};

    /** The folder the name was typed for */
    FString FolderNameOf{};
};
