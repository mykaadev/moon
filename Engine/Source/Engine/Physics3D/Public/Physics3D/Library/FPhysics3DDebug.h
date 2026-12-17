#pragma once

#include "CoreMinimal.h"
#include "Debug/DebugTypes.h"
#include "World/MEntity.h"

// The 3D physics' debug drawing: categories and collider lines, each layer in its own hue
class FPhysics3DDebug final
{
public: // Functions
    FPhysics3DDebug() = delete;

    /** Adds the lines of each 3D collider whose category is on in Debug */
    static void AddColliderShapes(
        const class MDebugDraw& Debug, class MWorld& World, float Alpha, TArray<FDebugShape>& Out);

    /** Adds the shapes of Entity's Mesh collider body at Where; made collision shows dimmer */
    static void AddMeshCollision(const class MPhysics3D& Physics, MEntity Entity, const FTransform& Where, FColor Color,
        TArray<FDebugShape>& Out);

    /** Adds the collision of the mesh Mesh at Where, with no physics; made collision shows dimmer */
    static void AddMeshDataCollision(
        const struct FMeshData& Mesh, const FTransform& Where, FColor Color, TArray<FDebugShape>& Out);

    /** Draws a short-lived cross where Contact's bodies touched, with a line from A to B */
    static void DrawContact(class MDebugDraw& Debug, const struct FContact3D& Contact);

    /** Draws in Debug the way a body at Location goes in a quarter of a second at Velocity */
    static void DrawVelocity(class MDebugDraw& Debug, const FVector& Location, const FVector& Velocity);

private: // Functions
    /** Adds the debug lines of Entity's Collider at Blended, in its layer's color */
    static void AddCollider(const class MDebugDraw& Debug, const class MPhysics3D* Physics, MEntity Entity,
        const struct FCollider3DComponent& Collider, const FTransform& Blended, TArray<FDebugShape>& Out);

    /** Adds Entity's Joint as a line to its held body, and a hinge's axis with a ring, in Color */
    static void AddJoint(class MWorld& World, MEntity Entity, const struct FJoint3DComponent& Joint,
        const struct FTransformComponent& Transform, float Alpha, FColor Color, TArray<FDebugShape>& Out);

    /** The color of a collider on Layer: Base on Default, mixed with the layer's hue otherwise */
    [[nodiscard]] static FColor GetLayerColor(const class MPhysics3D* Physics, FStringView Layer, FColor Base);

    /** Adds the lines of the physics shape ShapeId as placed at Where */
    static void AddShape(TArray<FDebugShape>& Out, FColor Color, uint64 ShapeId, const FTransform& Where);

    /** Adds each edge of Hull, a convex hull in meters, once, placed at Where */
    static void AddHull(TArray<FDebugShape>& Out, FColor Color, const struct b3HullData& Hull, const FTransform& Where);

    /** Adds a coarse grid over Collider's height field from Physics heights */
    static void AddHeightField(const class MPhysics3D* Physics, const struct FCollider3DComponent& Collider,
        const FTransform& Where, FColor Color, TArray<FDebugShape>& Out);
};
