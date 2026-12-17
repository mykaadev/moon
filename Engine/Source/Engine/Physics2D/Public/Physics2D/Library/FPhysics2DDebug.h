#pragma once

#include "CoreMinimal.h"
#include "Debug/DebugTypes.h"

// The 2D physics' debug drawing: its categories and the collider shapes
class FPhysics2DDebug final
{
public: // Functions
    FPhysics2DDebug() = delete;

    /** Adds the shape of each collider whose category is on in Debug, blended Alpha into the step */
    static void AddColliderShapes(
        const class MDebugDraw& Debug, class MWorld& World, float Alpha, TArray<FDebugShape>& Out);

    /** Draws a short-lived dot where Contact's bodies touched, with a line from A to B */
    static void DrawContact(class MDebugDraw& Debug, const struct FScenePlane& Plane, const struct FContact2D& Contact);

    /** Draws in Debug the way a body at Location goes on Plane in a quarter of a second at Velocity */
    static void DrawVelocity(
        class MDebugDraw& Debug, const struct FScenePlane& Plane, const FVector& Location, FVector2 Velocity);
};
