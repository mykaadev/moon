#pragma once

#include "Core/CoreMinimal.h"
#include "World/Debug/Types/DebugTypes.h"

// The 2D physics' debug drawing: its categories and the collider shapes
class LPhysics2DDebugLibrary final
{
public: // Functions
    LPhysics2DDebugLibrary() = delete;

    /** Adds the shape of each collider whose category is on in Debug, blended Alpha into the step */
    static void AddColliderShapes(
        const class SDebugDrawSubsystem& Debug, class MWorld& World, float Alpha, TArray<FDebugShape>& Out);

    /** Adds the sides of the outlines in view, such as those of tile layers, while colliders or bodies are shown */
    static void AddOutlineShapes(
        const class SDebugDrawSubsystem& Debug, class MWorld& World, float Alpha, TArray<FDebugShape>& Out);

    /** Adds a line from each joint to the body that it holds on to, and a ring where a hinge turns, while bodies are shown */
    static void AddJointShapes(
        const class SDebugDrawSubsystem& Debug, class MWorld& World, float Alpha, TArray<FDebugShape>& Out);

    /** Draws a short-lived dot where Contact's bodies touched, with a line from A to B */
    static void DrawContact(class MWorld& World, const struct FScenePlane& Plane, const struct FContact2D& Contact);

    /** Draws in World the way a body at Location goes on Plane in a quarter of a second at Velocity */
    static void DrawVelocity(
        class MWorld& World, const struct FScenePlane& Plane, const FVector& Location, FVector2 Velocity);
};
