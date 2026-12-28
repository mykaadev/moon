#pragma once

#include "Core/CoreMinimal.h"
#include "World/Debug/Types/FDebugBodies.h"

// What the Physics panel lists
struct FPhysicsPanelView final
{
    /** The bodies that match the search */
    TArray<FDebugBody> Bodies;

    /** The contacts with a body that matches the search */
    TArray<FDebugContact> Contacts;

    /** How many there are, such as "214 bodies, 12 awake, 96 contacts"; empty without bodies */
    FString Summary;
};

// A body as its row shows it
struct FPhysicsBodyView final
{
    /** How it moves, such as "Dynamic" */
    FString Type;

    /** Its shape, such as "Box 3D" */
    FString Shape;

    /** The layer it is on; empty in 2D, which has none */
    FString Layer;

    /** Its speed in centimeters a second, or a dash for one that never moves */
    FString Speed;

    /** "Awake", "Asleep", "Sensor", or a dash for a static body */
    FStringView State = "-";
};
