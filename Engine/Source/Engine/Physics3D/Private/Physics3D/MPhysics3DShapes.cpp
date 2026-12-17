#include "Physics3D/MPhysics3D.h"

#include "Components/Data/Components.h"
#include "Physics3D/Library/FBox3D.h"
#include "Physics3D/MPhysics3DCollisions.h"

#include <box3d/box3d.h>

/** The shortest capsule, from the center of one end to the other, in centimeters; a shorter one is a sphere */
static constexpr float MinCapsuleLength = 1.0f;

void MPhysics3D::MakeBody(FBody& Body, const FTransform& WorldTransform)
{
    const FBody3DComponent* const Settings = Body.Entity.FindComponent<FBody3DComponent>();
    const FCollider3DComponent* const Collider = Body.Entity.FindComponent<FCollider3DComponent>();
    Body.Settings = Settings != nullptr ? TOptional<FBody3DComponent>(*Settings) : TOptional<FBody3DComponent>();
    Body.Collider = Collider != nullptr
        ? TOptional<FCollider3DComponent>(GetScaledCollider(*Collider, WorldTransform.Scale))
        : TOptional<FCollider3DComponent>();
    Body.bWheel = Body.Entity.HasComponent<FWheel3DComponent>();
    Body.bListens = Body.Entity.HasComponent<FBody3DEvents>();
    Body.MeshKey = Collider != nullptr && Collider->Shape == ECollider3DShape::Mesh
        ? MCollisions::GetMeshKey(Body.Entity, *Collider)
        : FMeshKey();
    Body.Transform = WorldTransform;
    if (Settings != nullptr && Settings->Type != EBody3DType::Static && Collider != nullptr
        && Collider->Shape == ECollider3DShape::HeightField)
    {
        FLog::Warning(LogPhysics3D,
            "The height field of '{}' is static; it does not move with its Body 3D. Remove the Body 3D, or make it "
            "static.",
            Body.Entity.GetName());
    }

    // The body where the entity is, with its settings; a collider alone is a static body
    const b3BodyDef Definition =
        FBox3D::MakeBodyDef(Origin, WorldTransform, Body.Entity.GetNumber(), Body.Settings, Body.Collider, Body.bWheel);
    Body.BodyId = b3StoreBodyId(b3CreateBody(b3LoadWorldId(WorldId), &Definition));
    Body.bEnabled = true;
    if (Body.Collider.IsSet())
    {
        MakeShape(Body, *Body.Collider);
        ApplyMass(Body);
    }

    // The wheels and joints on the entity join its new body, and so may the joints waiting for their other body
    for (const MEntity Child : Body.Entity.GetChildren())
    {
        if (Child.HasComponent<FWheel3DComponent>() || Child.HasComponent<FJoint3DComponent>())
        {
            JointsToTake.Add(Child);
        }
    }
    JointsToTake.Append(WaitingJoints);
    WaitingJoints.SetNum(0);
}

void MPhysics3D::RemakeShapes(FBody& Body)
{
    // The old shapes go with what they touched; the body's mass comes from the new ones
    const b3BodyId Id = b3LoadBodyId(Body.BodyId);
    const TArray<b3ShapeId> Shapes = FBox3D::GetShapes(Id);
    for (const b3ShapeId Shape : Shapes)
    {
        b3DestroyShape(Shape, false);
    }
    DestroyHeightField(Body);
    ForgetTouches(Body.Entity);
    if (Body.Collider.IsSet())
    {
        MakeShape(Body, *Body.Collider);
    }
    ApplyMass(Body);
}

void MPhysics3D::ChangeMaterial(FBody& Body, const FCollider3DComponent& NewCollider)
{
    const FCollider3DComponent& Old = *Body.Collider;
    for (const b3ShapeId Shape : FBox3D::GetShapes(b3LoadBodyId(Body.BodyId)))
    {
        if (NewCollider.Density != Old.Density)
        {
            b3Shape_SetDensity(Shape, NewCollider.Density, false);
        }
        if (NewCollider.Friction != Old.Friction)
        {
            b3Shape_SetFriction(Shape, NewCollider.Friction);
        }
        if (NewCollider.Restitution != Old.Restitution)
        {
            b3Shape_SetRestitution(Shape, NewCollider.Restitution);
        }
        if (NewCollider.Layer != Old.Layer)
        {
            b3Filter Filter = b3Shape_GetFilter(Shape);
            Filter.categoryBits = AddLayer(NewCollider.Layer);
            b3Shape_SetFilter(Shape, Filter, true);
        }
    }
    const bool bDensityChanged = NewCollider.Density != Old.Density;
    Body.Collider = NewCollider;
    if (bDensityChanged)
    {
        ApplyMass(Body);
    }
}

void MPhysics3D::RemoveBody(int32 Index)
{
    DestroyBody(Bodies[Index]);
    BodyIndices.Remove(Bodies[Index].Entity.GetNumber());
    Bodies.RemoveAtSwap(Index);
    if (Index < Bodies.Num())
    {
        BodyIndices.Add(Bodies[Index].Entity.GetNumber(), Index);
    }
}

void MPhysics3D::DestroyBody(FBody& Body)
{
    // Destroying a body also destroys every joint on it; the entity of each, read from the joint, takes it again
    const b3BodyId Id = b3LoadBodyId(Body.BodyId);
    if (b3Body_IsValid(Id))
    {
        for (const b3JointId Joint : FBox3D::GetJoints(Id))
        {
            const int32* const Index = BodyIndices.Find(FBox3D::FromUserData(b3Joint_GetUserData(Joint)));
            if (Index != nullptr)
            {
                JointsToTake.Add(Bodies[*Index].Entity);
            }
        }
        b3DestroyBody(Id);
    }
    DestroyHeightField(Body);
    DestroyWheel(Body);
    DestroyJoint(Body);
    ForgetTouches(Body.Entity);
}

void MPhysics3D::DestroyHeightField(FBody& Body)
{
    if (Body.HeightField != nullptr)
    {
        b3DestroyHeightField(Body.HeightField);
        Body.HeightField = nullptr;
        bHeightFieldsDestroyed = true;
    }
}

void MPhysics3D::ForgetTouches(MEntity Entity)
{
    // Box3D reports the old shapes' ends without their bodies, so each pair counts again from the begins of the next step
    for (FTouch& Touch : Touching)
    {
        if (Touch.A == Entity || Touch.B == Entity)
        {
            Touch.ShapePairs = 0;
        }
    }
}

void MPhysics3D::ApplyMass(FBody& Body)
{
    const b3BodyId Id = b3LoadBodyId(Body.BodyId);
    if (b3Body_GetType(Id) == b3_dynamicBody)
    {
        LimitInertia(Body);
    }
    b3Body_ApplyMassFromShapes(Id);
}

void MPhysics3D::LimitInertia(FBody& Body)
{
    const b3BodyId Id = b3LoadBodyId(Body.BodyId);
    const double Factor = FBox3D::GetInertiaDensityScale(Id);
    if (Factor >= 1.0)
    {
        return;
    }
    for (const b3ShapeId Shape : FBox3D::GetShapes(Id))
    {
        b3Shape_SetDensity(Shape, static_cast<float>(b3Shape_GetDensity(Shape) * Factor), false);
    }
    if (!Body.bHeavyWarned)
    {
        Body.bHeavyWarned = true;
        FLog::Warning(LogPhysics3D,
            "'{}' is too big and heavy for a dynamic body: its density is made {:.3g} times lower, so Box3D can turn "
            "it. Make it static or kinematic, or smaller.",
            Body.Entity.GetName(), 1.0 / Factor);
    }
}

void MPhysics3D::MakeShape(FBody& Body, const FCollider3DComponent& Collider)
{
    const b3BodyId Id = b3LoadBodyId(Body.BodyId);
    MCollisions::FAssetCollision* const Collision =
        Collider.Shape == ECollider3DShape::Mesh ? Collisions->Find(Body.MeshKey) : nullptr;
    const bool bRoundPieces = Collision != nullptr
        && Collision->Pieces.ContainsByPredicate([](const MCollisions::FPiece& Piece)
    {
        return Piece.Hull == nullptr;
    });
    const b3ShapeDef Shape = GetShapeDef(Body, Collider, bRoundPieces);
    const b3Vec3 Offset = FBox3D::ToMeters(Collider.Offset);
    switch (Collider.Shape)
    {
    case ECollider3DShape::Sphere:
    {
        FBox3D::AddRoundShape(Id, Shape, Offset, Offset, FBox3D::ToMeters(Collider.Radius));
        return;
    }
    case ECollider3DShape::Box:
    {
        const FVector Half = Collider.Size * FBox3D::ToMeters(0.5f);
        const b3BoxHull Box = b3MakeOffsetBoxHull(Half.X, Half.Y, Half.Z, Offset);
        b3CreateHullShape(Id, &Shape, &Box.base);
        return;
    }
    case ECollider3DShape::Capsule:
    {
        // A capsule no taller than its width is a ball
        const float Reach = Collider.Height * 0.5f - Collider.Radius;
        const float HalfLength = Reach * 2.0f < MinCapsuleLength ? 0.0f : FBox3D::ToMeters(Reach);
        const b3Vec3 Start = b3Vec3(Offset.x, Offset.y, Offset.z - HalfLength);
        const b3Vec3 End = b3Vec3(Offset.x, Offset.y, Offset.z + HalfLength);
        FBox3D::AddRoundShape(Id, Shape, Start, End, FBox3D::ToMeters(Collider.Radius));
        return;
    }
    case ECollider3DShape::Mesh:
    {
        // A mesh that could not be read was reported when the take readied it
        if (Collision != nullptr && Collision->Mesh.IsValid())
        {
            MakeMeshShapes(Body, Shape);
        }
        return;
    }
    case ECollider3DShape::HeightField:
    {
        MakeHeightFieldShape(Body, Collider, Shape);
        return;
    }
    }
}

b3ShapeDef MPhysics3D::GetShapeDef(FBody& Body, const FCollider3DComponent& Collider, bool bRoundPieces)
{
    // The shapes of a body that listens report what they touch, which costs at scale; every shape but a height field or
    // triangles is noticed by sensors: Box3D cannot test a sensor against them. Each shape is on its layer, and meets every one
    b3ShapeDef Shape = b3DefaultShapeDef();
    Shape.updateBodyMass = false;
    Shape.density = Collider.Density;
    Shape.baseMaterial.friction = Collider.Friction;
    Shape.baseMaterial.restitution = Collider.Restitution;
    Shape.isSensor = Collider.bSensor;
    Shape.enableSensorEvents = Collider.Shape != ECollider3DShape::HeightField;
    Shape.enableContactEvents = Body.bListens && !Collider.bSensor;
    Shape.filter.categoryBits = AddLayer(Collider.Layer);
    if (!Body.bStretchWarned
        && (FBox3D::IsStretched(Collider, Body.Transform.Scale)
            || (bRoundPieces && FBox3D::IsUneven(Body.Transform.Scale))))
    {
        Body.bStretchWarned = true;
        FLog::Warning(LogPhysics3D,
            "'{}' scales its round collision unevenly; it stays round, at the smallest scale. Scale it evenly, or use "
            "boxes or hulls.",
            Body.Entity.GetName());
    }
    return Shape;
}

void MPhysics3D::MakeHeightFieldShape(FBody& Body, const FCollider3DComponent& Collider, const b3ShapeDef& Shape)
{
    const FGrayImage* const Map = Collisions->LoadHeightMap(Collider.HeightMap, Body.Entity);
    if (Map == nullptr)
    {
        return;
    }
    if (Map->Height < 2 || Map->Width < 2 || Collider.HeightRange.Y <= Collider.HeightRange.X)
    {
        Collisions->Report(FMeshKey(Collider.HeightMap), Body.Entity,
            "A height field needs an image of at least 2 by 2 pixels, and a Height Range whose Y is above its X.");
        return;
    }
    Body.HeightField = FBox3D::MakeHeightField(*Map, Collider);
    b3CreateHeightFieldShape(b3LoadBodyId(Body.BodyId), &Shape, Body.HeightField);
}

void MPhysics3D::MakeMeshShapes(FBody& Body, const b3ShapeDef& Shape)
{
    // The take readied what the body needs; a need it did not foresee is made here, on this thread
    MCollisions::FAssetCollision& Collision = *Collisions->Find(Body.MeshKey);
    const b3BodyId Id = b3LoadBodyId(Body.BodyId);
    const bool bTriangles = FBox3D::UsesTriangles(b3Body_GetType(Id), Shape.isSensor);
    Collision.Wanted |=
        bTriangles ? MCollisions::FAssetCollision::TrianglesPart : MCollisions::FAssetCollision::HullPart;
    if (Collision.NeedsBuild())
    {
        MCollisions::Build(Collision);
    }
    if (Collision.Part == MCollisions::FAssetCollision::MissingPart)
    {
        const FStaticMeshComponent* const Drawn = Body.Entity.FindComponent<FStaticMeshComponent>();
        const FString Part = Drawn != nullptr ? Drawn->Part : FString();
        Collisions->Report(
            Body.MeshKey, Body.Entity, FString::Format("It has no part '{}', the part its Static Mesh draws.", Part));
        return;
    }

    // The art's pieces; a ball or a capsule keeps its roundness, so it takes the smallest of the scale's axes
    const FVector Scale = Body.Transform.Scale;
    for (const MCollisions::FPiece& Piece : Collision.Pieces)
    {
        if (Piece.Hull != nullptr)
        {
            AddHullShape(Body, Piece.Hull, Shape);
            continue;
        }
        const b3Vec3 Start = FBox3D::ToMeters(Piece.Start * Scale);
        const b3Vec3 End = FBox3D::ToMeters(Piece.End * Scale);
        FBox3D::AddRoundShape(Id, Shape, Start, End, FBox3D::ToMeters(Piece.Radius * Scale.GetAbs().GetMin()));
    }
    if (!Collision.Pieces.IsEmpty())
    {
        return;
    }

    // Without pieces, a static body collides on the mesh's own triangles; any other body, and a sensor, on one hull around them
    if (bTriangles)
    {
        if (Collision.Triangles == nullptr)
        {
            Collisions->Report(Body.MeshKey, Body.Entity, "It has no triangles that are not flat.");
            return;
        }
        b3ShapeDef Triangles = Shape;
        Triangles.enableSensorEvents = false;
        b3CreateMeshShape(Id, &Triangles, Collision.Triangles, FBox3D::ToDirection(Scale));
        return;
    }
    if (Collision.Hull == nullptr)
    {
        Collisions->Report(
            Body.MeshKey, Body.Entity, "Its points lie on a plane or a line, or there are fewer than four.");
        return;
    }
    AddHullShape(Body, Collision.Hull, Shape);
}

void MPhysics3D::AddHullShape(const FBody& Body, const b3HullData* Hull, const b3ShapeDef& Shape)
{
    // A hull follows the entity's scale exactly, at any scale, even a mirrored one
    b3Transform Unmoved;
    Unmoved.p = b3Vec3_zero;
    Unmoved.q = b3Quat_identity;
    const b3ShapeId Made = b3CreateTransformedHullShape(
        b3LoadBodyId(Body.BodyId), &Shape, Hull, Unmoved, FBox3D::ToDirection(Body.Transform.Scale));
    if (B3_IS_NULL(Made))
    {
        // Only this entity's scale is wrong; other entities may use the mesh
        FLog::Error(LogPhysics3D,
            "The collision of '{}' is flat at the entity's scale. Give the entity a scale above zero on every axis.",
            Body.Entity.GetName());
    }
}

FCollider3DComponent MPhysics3D::GetScaledCollider(const FCollider3DComponent& Collider, const FVector& Scale)
{
    if (Collider.Shape == ECollider3DShape::Mesh)
    {
        return Collider;
    }
    const FVector Size = Scale.GetAbs();
    FCollider3DComponent Scaled = Collider;
    Scaled.Offset = Collider.Offset * Scale;
    switch (Collider.Shape)
    {
    case ECollider3DShape::Sphere: Scaled.Radius = Collider.Radius * Size.GetMin(); break;
    case ECollider3DShape::Box:    Scaled.Size = Collider.Size * Size; break;
    case ECollider3DShape::Capsule:
        Scaled.Radius = Collider.Radius * FMath::Min(Size.X, Size.Y);
        Scaled.Height = Collider.Height * Size.Z;
        break;
    case ECollider3DShape::HeightField:
        Scaled.Size = FVector(Collider.Size.X * Size.X, Collider.Size.Y * Size.Y, Collider.Size.Z);
        Scaled.HeightRange = Collider.HeightRange * Size.Z;
        break;
    case ECollider3DShape::Mesh: break;
    }
    return Scaled;
}
