#pragma once

#include "Core/CoreMinimal.h"
#include "World/Types/FEntity.h"

// A physics body, as a tool lists it; its entity has the rest
struct FDebugBody final
{
    /** The entity */
    FEntity Entity;

    /** True while the physics moves it; a body at rest sleeps, and a static one never wakes */
    bool bAwake = false;

    /** True for a body of the 3D physics, false for one of the 2D physics */
    bool b3D = false;
};

// Two bodies that touch now
struct FDebugContact final
{
    /** No bodies yet */
    FDebugContact() = default;

    /** InA and InB, where InA is a sensor when bInSensor */
    FDebugContact(FEntity InA, FEntity InB, bool bInSensor = false)
        : A(InA)
        , B(InB)
        , bSensor(bInSensor)
    {
    }

    /** One of them; the sensor, when there is one */
    FEntity A;

    /** The other */
    FEntity B;

    /** True when A is a sensor that B is in */
    bool bSensor = false;
};

// Every body and contact of a world's physics; a tool asks for it, a game does not need it
struct FDebugBodies final
{
    /** The bodies */
    TArray<FDebugBody> Bodies;

    /** What touches now, each pair once */
    TArray<FDebugContact> Contacts;
};
