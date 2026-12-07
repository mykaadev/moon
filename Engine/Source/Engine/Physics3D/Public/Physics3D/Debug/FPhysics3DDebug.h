#pragma once

#include "CoreMinimal.h"
#include "Debug/DebugTypes.h"
#include "World/MEntity.h"

// The 3D physics' debug drawing: the same categories as the 2D physics' (static colliders,
// moving bodies, triggers, contacts and velocities), and the shapes of the 3D colliders as
// lines in the world, read from their components, each layer but Default in its own hue
class FPhysics3DDebug final
{
public: // Functions
    FPhysics3DDebug() = delete;

    /** Adds the physics' categories to Debug, in the colors of the debug drawing board; categories already there stay */
    static void AddCategories(class MDebugDraw& Debug);

    /**
     * Adds to Out the lines of each 3D collider of World whose category is on in Debug: static
     * colliders, moving bodies and triggers, where their transforms are blended Alpha of the way
     * from the last step to this one. Spheres, boxes and capsules come from their components,
     * so they show in a world that never steps, such as an editor's; mesh collision and height
     * fields come from the world's physics. Without it, a height field shows as its bounds, and
     * a mesh's collision does not show. With moving bodies on, each Joint 3D shows as a line to
     * the body it holds on to, and a hinge also as its axis with a ring around it
     */
    static void AddColliderShapes(
        const class MDebugDraw& Debug, class MWorld& World, float Alpha, TArray<FDebugShape>& Out);

    /**
     * Adds to Out the shapes of Entity's body, made from its Mesh collider, placed at Where's
     * place and turn: the art's pieces in Color, or else the triangles or the one hull made from
     * the full mesh, dimmer, so made collision stands apart from authored collision. A mesh of
     * many triangles shows only an even share of them, so the lines stay few
     */
    static void AddMeshCollision(const class MPhysics3D& Physics, MEntity Entity, const FTransform& Where, FColor Color,
        TArray<FDebugShape>& Out);

    /**
     * Adds to Out the collision the mesh Mesh gives, placed at Where, with no physics: the edges
     * of each of the art's pieces in Color, at their nodes; for the body and each part without
     * pieces of their own, the edges of their full triangles, dimmer, as a static body collides
     * on them, each part's at its node in the rest pose. A mesh of many triangles
     * shows only an even share of them. A dynamic body's hull is not shown: physics builds it
     */
    static void AddMeshDataCollision(
        const struct FMeshData& Mesh, const FTransform& Where, FColor Color, TArray<FDebugShape>& Out);

    /** Adds the twelve edges of a box of Size around Center, turned by Rotation */
    static void AddBox(
        TArray<FDebugShape>& Out, FColor Color, const FVector& Center, const FVector& Size, const FQuat& Rotation);

    /** Draws in Debug, for a short while, a small cross where Contact's bodies touched, with a line along the way from A to B */
    static void DrawContact(class MDebugDraw& Debug, const struct FContact3D& Contact);

    /** Draws in Debug the way a body at Location goes in a quarter of a second at Velocity */
    static void DrawVelocity(class MDebugDraw& Debug, const FVector& Location, const FVector& Velocity);

private: // Functions
    /** Adds the lines of Entity's Collider at Blended, when its category is on in Debug, in its layer's color */
    static void AddCollider(const class MDebugDraw& Debug, const class MPhysics3D* Physics, MEntity Entity,
        const struct FCollider3DComponent& Collider, const FTransform& Blended, TArray<FDebugShape>& Out);

    /** Adds Entity's Joint as a line to the body it holds on to, and a hinge's axis with a ring around it, in Color, blended Alpha of the way into the step */
    static void AddJoint(class MWorld& World, MEntity Entity, const struct FJoint3DComponent& Joint,
        const struct FTransformComponent& Transform, float Alpha, FColor Color, TArray<FDebugShape>& Out);

    /** The color of a collider on the layer Layer whose category's color is Base: Base on Default, mixed with the layer's own hue on any other */
    [[nodiscard]] static FColor GetLayerColor(const class MPhysics3D* Physics, FStringView Layer, FColor Base);

    /** Adds a circle of Radius around Center, across the axes A and B, as lines */
    static void AddCircle(TArray<FDebugShape>& Out, FColor Color, const FVector& Center, const FVector& A,
        const FVector& B, float Radius);

    /** Adds three circles of Radius around Center, across the axes of Rotation */
    static void AddSphere(
        TArray<FDebugShape>& Out, FColor Color, const FVector& Center, const FQuat& Rotation, float Radius);

    /** Adds a capsule of Radius whose ends' centers are Start and End, as a sphere at each end and four lines between; one sphere when they meet */
    static void AddCapsule(TArray<FDebugShape>& Out, FColor Color, const FVector& Start, const FVector& End,
        const FQuat& Rotation, float Radius);

    /** Adds the line from From to To */
    static void AddLine(TArray<FDebugShape>& Out, FColor Color, const FVector& From, const FVector& To);

    /** Adds the lines of the physics shape ShapeId, a stored id, as it lies on its body placed at Where */
    static void AddShape(TArray<FDebugShape>& Out, FColor Color, uint64 ShapeId, const FTransform& Where);

    /** Adds each edge of Hull, a convex hull in meters, once, placed at Where */
    static void AddHull(TArray<FDebugShape>& Out, FColor Color, const struct b3HullData& Hull, const FTransform& Where);

    /** Adds a coarse grid of lines over the height field of Collider, with its scale in it, from the heights Physics holds, placed at Where's place and turn; its bounds without them */
    static void AddHeightField(const class MPhysics3D* Physics, const struct FCollider3DComponent& Collider,
        const FTransform& Where, FColor Color, TArray<FDebugShape>& Out);

public: // Variables
    /** The categories' names, as the console's show and the setting debug.Show write them */
    static constexpr FStringView Colliders = "colliders";
    static constexpr FStringView Bodies = "bodies";
    static constexpr FStringView Triggers = "triggers";
    static constexpr FStringView Contacts = "contacts";
    static constexpr FStringView Velocities = "velocities";
};
