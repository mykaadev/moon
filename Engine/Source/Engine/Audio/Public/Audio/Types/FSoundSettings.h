#pragma once

#include "Audio/Effects/Types/FSoundEffect.h"
#include "Core/CoreMinimal.h"

// What a scene does to the sounds of one bus
struct FSoundBusSettings final
{
    /** The bus */
    MPROPERTY(EditAnywhere, Tooltip("The bus of the sounds, such as Effects, Music or one of your own"))
    FString Bus = "Effects";

    /** What its sounds go through */
    MPROPERTY(EditAnywhere, Tooltip("What its sounds go through, from the first to the last"))
    TArray<TAnyOf<FSoundEffect>> Effects;
};

// How the sounds of one scene meet what stands in it
struct MSTRUCT(DisplayName("Sound"), Tooltip("How sounds meet what stands in the scene")) FSoundSettings final
{
    /** True when what is solid changes how placed sounds are heard */
    MPROPERTY(EditAnywhere, DisplayName("Walls Count"), Tooltip("What has a collider, in 2D or in 3D, muffles the sounds behind it, bounces those before it and makes closed places ring. A sound comes around a corner and through an open door. Turn it off when nothing of this should be heard"))
    bool bWallsCount = true;

    /** How loud closed places ring */
    MPROPERTY(EditAnywhere, ClampMin(0), ClampMax(2), Tooltip("How loud rooms and caves ring. The size of the place and its walls say for how long"))
    float Rooms = 1.0f;

    /** How loud far walls answer */
    MPROPERTY(EditAnywhere, ClampMin(0), ClampMax(2), Tooltip("How loud the echo of a wall far away is"))
    float Echoes = 1.0f;

    /** How much movement changes the tone */
    MPROPERTY(EditAnywhere, ClampMin(0), ClampMax(5), Tooltip("How much higher a sound is that comes closer, and how much lower one that goes away: 1 as in the air, 0 not at all"))
    float Doppler = 1.0f;

    /** What a wall without a Sound Surface does */
    MPROPERTY(EditAnywhere, Advanced, ClampMin(0), ClampMax(1), Tooltip("How much of a sound a wall swallows: 0.02 is tiles, 0.15 wood, 0.6 a curtain. A Sound Surface says it for one entity"))
    float WallsAbsorb = 0.12f;

    MPROPERTY(EditAnywhere, Advanced, ClampMin(0), ClampMax(1), Tooltip("How much of a sound goes through 20 cm of a wall. A Sound Surface says it for one entity"))
    float WallsLetThrough = 0.2f;

    /** What the buses do */
    MPROPERTY(EditAnywhere, Tooltip("Effects for all the sounds of a bus"))
    TArray<FSoundBusSettings> Buses;
};
