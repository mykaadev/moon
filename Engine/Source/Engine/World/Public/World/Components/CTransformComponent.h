#pragma once

#include "Core/CoreMinimal.h"

// Where an entity is: gameplay writes Local; the world computes World each step
struct CTransformComponent final
{
    /** Relative to the parent, or to the world without one */
    MPROPERTY(EditAnywhere)
    FTransform Local;

    /** While bMounted, a place in the parent's space that Local is relative to, such as that of a bone. What finds the place writes both */
    FTransform Mount;
    bool bMounted = false;

    /** In the world, after the last step. Read it; the world writes it */
    FTransform World;

    /** In the world, one step earlier, for blending between steps */
    FTransform PreviousWorld;

    /** The transform pass that computed World, so each transform is computed once */
    uint64 Pass = 0;

    /** True once World has been computed */
    bool bHasWorld = false;

    /** Set after a long move, such as through a portal, so the next update does not blend */
    bool bTeleport = false;

    /** True when World was last computed for a teleport of the entity or a parent */
    bool bLastMoveTeleported = false;

    /** How many times a teleport moved World, so what reads it now and then misses none */
    uint32 Teleports = 0;

    /** True while World moved and its blending has not restarted yet */
    bool bMoved = false;
};
