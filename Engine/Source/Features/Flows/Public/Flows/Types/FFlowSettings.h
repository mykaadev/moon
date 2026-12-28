#pragma once

#include "Assets/Types/FAssetId.h"
#include "Core/CoreMinimal.h"
#include "World/Types/FEntityRef.h"

// A flow that starts with a scene
struct MSTRUCT(DisplayName("Flow")) FSceneFlow final
{
    MPROPERTY(EditAnywhere, AssetType("Flow"), Tooltip("The steps to run"))
    FAssetId Flow;

    MPROPERTY(EditAnywhere, DisplayName("Entity"), Tooltip("The one that it is about, such as a door. Steps that name nobody mean this one, and names look among its children first"))
    FEntityRef Entity;

    MPROPERTY(EditAnywhere, Advanced, DisplayName("Save Name"), Tooltip("Set it to keep the progress of the flow in a save. No two flows have the same"))
    FString SaveName;
};

// The flows of one scene
struct MSTRUCT(DisplayName("Flows"), Tooltip("The flows that start with the scene, all at once")) FFlowSettings final
{
    MPROPERTY(EditAnywhere, DisplayName("Start With the Scene"), Tooltip("They run side by side. The same flow can be there several times, each about another entity"))
    TArray<FSceneFlow> Flows;
};
