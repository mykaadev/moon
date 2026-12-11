#pragma once

#include "CoreMinimal.h"
#include "Debug/DebugTypes.h"

// The 2D physics' debug drawing: its categories (static colliders, moving bodies, triggers,
// contacts and velocities), and the shapes of the colliders, read from their components
class FPhysics2DDebug final
{
public: // Functions
    FPhysics2DDebug() = delete;

    /** Registers the physics' categories in Categories, in the colors of the debug drawing board */
    static void RegisterCategories(class MDebugCategories& Categories);

    /**
     * Adds to Out the shape of each collider of World whose category is on in Debug: static
     * colliders, moving bodies and triggers, from their components, where their transforms are
     * blended Alpha of the way from the last step to this one. It reads the components, so it
     * works in a world that never steps, such as an editor's
     */
    static void AddColliderShapes(
        const class MDebugDraw& Debug, class MWorld& World, float Alpha, TArray<FDebugShape>& Out);

    /** Draws in Debug, for a short while, a dot where Contact's bodies touched on Plane, with a line along the way from A to B */
    static void DrawContact(class MDebugDraw& Debug, const struct FScenePlane& Plane, const struct FContact2D& Contact);

    /** Draws in Debug the way a body at Location goes on Plane in a quarter of a second at Velocity */
    static void DrawVelocity(
        class MDebugDraw& Debug, const struct FScenePlane& Plane, const FVector& Location, FVector2 Velocity);

public: // Variables
    /** The categories' names, as the console's show and the setting debug.Show write them */
    static constexpr FStringView Colliders = "colliders";
    static constexpr FStringView Bodies = "bodies";
    static constexpr FStringView Triggers = "triggers";
    static constexpr FStringView Contacts = "contacts";
    static constexpr FStringView Velocities = "velocities";
};
