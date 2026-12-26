#pragma once

#include "Core/CoreMinimal.h"
#include "Core/Reflection/Types/TAnyOf.h"
#include "World/Types/FEntityRef.h"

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

// One link of CRegistryTestLinksComponent's list
struct FRegistryTestLink final
{
    /** The entity it points at */
    MPROPERTY(EditAnywhere)
    FEntityRef Target;
};

// A component with entity references inside a list of structs
struct CRegistryTestLinksComponent final
{
    /** The links */
    MPROPERTY(EditAnywhere)
    TArray<FRegistryTestLink> Links;
};

// A kind with one type, which points at an entity
struct MSTRUCT() FRegistryTestAct
{
};

struct FRegistryTestGoTo final : public FRegistryTestAct
{
    /** The entity to go to */
    MPROPERTY(EditAnywhere)
    FEntityRef Target;
};

// A component with entity references inside values of any type
struct CRegistryTestActsComponent final
{
    /** One act */
    MPROPERTY(EditAnywhere)
    TAnyOf<FRegistryTestAct> First;

    /** The acts after it */
    MPROPERTY(EditAnywhere)
    TArray<TAnyOf<FRegistryTestAct>> Then;
};
