#pragma once

#include "Common/CommonTypes.h"
#include "CoreMinimal.h"
#include "UI/UITypes.h"
#include "World/MWorld.h"
#include "DetailsPanel/DetailsPanelTypes.h"

// Details' state: the one source of truth for the tool, which only its library reads and writes
struct FDetailsData final
{
    /** The property search, and the Changed filter */
    FString Search{};
    bool bChangedOnly = false;

    /** The components that are folded, by their keys */
    TArray<FString> Folded{};

    /** The edit that is open while a field is held */
    TOptional<FDetailsEdit> Edit{};

    /** While several entities are edited together, the ones besides the primary, which an edit that begins takes in too */
    TArray<MEntity> EditOthers{};

    /** The paths whose "Multiple Values" was clicked, for the selection RevealedFor */
    TArray<FString> RevealedPaths{};
    TArray<MEntity> RevealedFor{};

    /** The paths changed while the current component's grid drew, which go to the other selected entities */
    TArray<FString> ChangedNow{};

    /** The property whose label was right-clicked, for its menu, and whether the menu opens next */
    MEntity ContextEntity{};
    FString ContextPath{};
    bool bOpenPropertyMenu = false;

    /** The name typed for the selected folder, and the folder it was typed for */
    FString FolderName{};
    FString FolderNameOf{};
};
