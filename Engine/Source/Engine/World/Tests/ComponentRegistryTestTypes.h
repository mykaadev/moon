#pragma once

#include "Components/Data/Components.h"
#include "Components/MComponentRegistry.h"
#include "Reflection/Library/FPropertyText.h"
#include "World/FEntityRef.h"
#include "World/MWorld.h"

// One stop of FRegistryTestGameSettings' list
struct FRegistryTestStop final
{
    /** How long the stop lasts, in seconds */
    MPROPERTY(EditAnywhere)
    float Wait = 1.0f;
};

// A struct of game settings, with a list
struct FRegistryTestGameSettings final
{
    /** A speed, in centimeters per second */
    MPROPERTY(EditAnywhere)
    float Speed = 100.0f;

    /** The stops, in order */
    MPROPERTY(EditAnywhere)
    TArray<FRegistryTestStop> Stops;
};

// One link of FRegistryTestLinksComponent's list
struct FRegistryTestLink final
{
    /** The entity it points at */
    MPROPERTY(EditAnywhere)
    FEntityRef Target;
};

// A component with entity references inside a list of structs
struct FRegistryTestLinksComponent final
{
    /** The links */
    MPROPERTY(EditAnywhere)
    TArray<FRegistryTestLink> Links;
};
