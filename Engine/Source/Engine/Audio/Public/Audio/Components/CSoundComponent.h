#pragma once

#include "Audio/Types/FSoundCue.h"
#include "Core/CoreMinimal.h"

// A sound at the place of the entity, which goes where the entity goes
struct MSTRUCT(DisplayName("Sound"), Tooltip("A sound at the place of the entity, such as a fire, a river or a radio")) CSoundComponent final
{
    /** What plays */
    MPROPERTY(EditAnywhere)
    FSoundCue Sound;

    /** True while it plays. One that does not loop plays again each time this is turned on */
    MPROPERTY(EditAnywhere, DisplayName("Plays"), Tooltip("Plays while this is on. One that does not loop plays once each time that it is turned on"))
    bool bPlays = true;

    /** True to go on until it is stopped */
    MPROPERTY(EditAnywhere, DisplayName("Loops"))
    bool bLoops = true;

    /** True for a sound without a place */
    MPROPERTY(EditAnywhere, DisplayName("Everywhere"), Tooltip("As loud wherever the listener is, such as music"))
    bool bEverywhere = false;

    /** True when walls change how it is heard */
    MPROPERTY(EditAnywhere, Advanced, DisplayName("Walls Count"), Tooltip("Turn it off to hear it through walls as if they were not there"))
    bool bWallsCount = true;

    [[nodiscard]] bool operator==(const CSoundComponent& Other) const = default;
};
