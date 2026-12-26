#include "Physics3D/Subsystems/SPhysics3DSubsystem.h"

#include "Physics3D/Components/CBody3DComponent.h"
#include "Physics3D/Components/CCollider3DComponent.h"
#include "Physics3D/Components/CJoint3DComponent.h"
#include "Physics3D/Components/CWheel3DComponent.h"
#include "Physics3D/Libraries/LBox3DLibrary.h"
#include "Physics3D/Subsystems/SPhysics3DSubsystemCollisions.h"
#include "Physics3D/Types/FBody3DEvents.h"
#include "World/Components/CStaticMeshComponent.h"
#include "World/Components/CTransformComponent.h"

#include <box3d/box3d.h>

/** The shortest capsule, from end center to end center, in centimeters */
static constexpr float MinCapsuleLength = 1.0f;

void SPhysics3DSubsystem::MakeBody(FBody& Body, const FTransform& WorldTransform)
{
    const CBody3DComponent* const Settings = Body.Entity.FindComponent<CBody3DComponent>();
    const CCollider3DComponent* const Collider = Body.Entity.FindComponent<CCollider3DComponent>();
    Body.Settings = Settings != nullptr ? TOptional<CBody3DComponent>(*Settings) : TOptional<CBody3DComponent>();
    Body.Collider = Collider != nullptr
        ? TOptional<CCollider3DComponent>(GetScaledCollider(*Collider, WorldTransform.Scale))
        : TOptional<CCollider3DComponent>();
    Body.bWheel = Body.Entity.HasComponent<CWheel3DComponent>();
    Body.bListens = Body.Entity.HasComponent<FBody3DEvents>();
    Body.MeshKey = Collider != nullptr && Collider->Shape == ECollider3DShape::Mesh
        ? MCollisions::GetMeshKey(Body.Entity, *Collider)
        : FMeshKey();
    Body.Transform = WorldTransform;
    if (Settings != nullptr && Settings->Type != EBody3DType::Static && Collider != nullptr
        && Collider->Shape == ECollider3DShape::HeightField)
    {
        LLogLibrary::Warning(LogPhysics3D,
            "The height field of '{}' is static; it does not move with its Body 3D. Remove the Body 3D, or make it "
            "static.",
            Body.Entity.GetName());
    }

    // The body where the entity is, with its settings; a collider alone is a static body
    const b3BodyDef Definition =
        LBox3DLibrary::MakeBodyDef(Origin, WorldTransform, Body.Entity.GetNumber(), Body.Settings, Body.Collider, Body.bWheel);
    Body.BodyId = b3StoreBodyId(b3CreateBody(b3LoadWorldId(WorldId), &Definition));
    Body.bEnabled = true;
    if (Body.Collider.IsSet())
    {
        MakeShape(Body, *Body.Collider);
        ApplyMass(Body);
    }

    // The wheels and joints on the entity join its new body
    for (const FEntity Child : Body.Entity.GetChildren())
    {
        if (Child.HasComponent<CWheel3DComponent>() || Child.HasComponent<CJoint3DComponent>())
        {
            JointsToTake.Add(Child);
        }
    }
    JointsToTake.Append(WaitingJoints);
    WaitingJoints.SetNum(0);
}

void SPhysics3DSubsystem::RemakeShapes(FBody& Body)
{
    // The old shapes go with what they touched; the body's mass comes from the new ones
    const b3BodyId Id = b3LoadBodyId(Body.BodyId);
    const TArray<b3ShapeId> Shapes = LBox3DLibrary::GetShapes(Id);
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

void SPhysics3DSubsystem::ChangeMaterial(FBody& Body, const CCollider3DComponent& NewCollider)
{
    const CCollider3DComponent& Old = *Body.Collider;
    for (const b3ShapeId Shape : LBox3DLibrary::GetShapes(b3LoadBodyId(Body.BodyId)))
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

void SPhysics3DSubsystem::RemoveBody(int32 Index)
{
    DestroyBody(Bodies[Index]);
    BodyIndices.Remove(Bodies[Index].Entity.GetNumber());
    Bodies.RemoveAtSwap(Index);
    if (Index < Bodies.Num())
    {
        BodyIndices.Add(Bodies[Index].Entity.GetNumber(), Index);
    }
}

void SPhysics3DSubsystem::DestroyBody(FBody& Body)
{
    // Destroying a body also destroys every joint on it
    const b3BodyId Id = b3LoadBodyId(Body.BodyId);
    if (b3Body_IsValid(Id))
    {
        for (const b3JointId Joint : LBox3DLibrary::GetJoints(Id))
        {
            const int32* const Index = BodyIndices.Find(LBox3DLibrary::FromUserData(b3Joint_GetUserData(Joint)));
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

void SPhysics3DSubsystem::DestroyHeightField(FBody& Body)
{
    if (Body.HeightField != nullptr)
    {
        b3DestroyHeightField(Body.HeightField);
        Body.HeightField = nullptr;
        bHeightFieldsDestroyed = true;
    }
}

void SPhysics3DSubsystem::ForgetTouches(FEntity Entity)
{
    // Box3D reports old shapes' ends without bodies, so each pair counts again
    for (FTouch& Touch : Touching)
    {
        if (Touch.A == Entity || Touch.B == Entity)
        {
            Touch.ShapePairs = 0;
        }
    }
}

void SPhysics3DSubsystem::ApplyMass(FBody& Body)
{
    const b3BodyId Id = b3LoadBodyId(Body.BodyId);
    if (b3Body_GetType(Id) == b3_dynamicBody)
    {
        LimitInertia(Body);
    }
    b3Body_ApplyMassFromShapes(Id);
}

void SPhysics3DSubsystem::LimitInertia(FBody& Body)
{
    const b3BodyId Id = b3LoadBodyId(Body.BodyId);
    const double Factor = LBox3DLibrary::GetInertiaDensityScale(Id);
    if (Factor >= 1.0)
    {
        return;
    }
    for (const b3ShapeId Shape : LBox3DLibrary::GetShapes(Id))
    {
        b3Shape_SetDensity(Shape, static_cast<float>(b3Shape_GetDensity(Shape) * Factor), false);
    }
    if (!Body.bHeavyWarned)
    {
        Body.bHeavyWarned = true;
        LLogLibrary::Warning(LogPhysics3D,
            "'{}' is too big and heavy for a dynamic body: its density is made {:.3g} times lower, so Box3D can turn "
            "it. Make it static or kinematic, or smaller.",
            Body.Entity.GetName(), 1.0 / Factor);
    }
}

void SPhysics3DSubsystem::MakeShape(FBody& Body, const CCollider3DComponent& Collider)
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
    const b3Vec3 Offset = LBox3DLibrary::ToMeters(Collider.Offset);
    switch (Collider.Shape)
    {
    case ECollider3DShape::Sphere:
    {
        LBox3DLibrary::AddRoundShape(Id, Shape, Offset, Offset, LBox3DLibrary::ToMeters(Collider.Radius));
        return;
    }
    case ECollider3DShape::Box:
    {
        const FVector Half = Collider.Size * LBox3DLibrary::ToMeters(0.5f);
        const b3BoxHull Box = b3MakeOffsetBoxHull(Half.X, Half.Y, Half.Z, Offset);
        b3CreateHullShape(Id, &Shape, &Box.base);
        return;
    }
    case ECollider3DShape::Capsule:
    {
        // A capsule no taller than its width is a ball
        const float Reach = Collider.Height * 0.5f - Collider.Radius;
        const float HalfLength = Reach * 2.0f < MinCapsuleLength ? 0.0f : LBox3DLibrary::ToMeters(Reach);
        const b3Vec3 Start = b3Vec3(Offset.x, Offset.y, Offset.z - HalfLength);
        const b3Vec3 End = b3Vec3(Offset.x, Offset.y, Offset.z + HalfLength);
        LBox3DLibrary::AddRoundShape(Id, Shape, Start, End, LBox3DLibrary::ToMeters(Collider.Radius));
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

b3ShapeDef SPhysics3DSubsystem::GetShapeDef(FBody& Body, const CCollider3DComponent& Collider, bool bRoundPieces)
{
    // Listening bodies report what they touch, which costs at scale; sensors notice most shapes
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
        && (LBox3DLibrary::IsStretched(Collider, Body.Transform.Scale)
            || (bRoundPieces && LBox3DLibrary::IsUneven(Body.Transform.Scale))))
    {
        Body.bStretchWarned = true;
        LLogLibrary::Warning(LogPhysics3D,
            "'{}' scales its round collision unevenly; it stays round, at the smallest scale. Scale it evenly, or use "
            "boxes or hulls.",
            Body.Entity.GetName());
    }
    return Shape;
}

void SPhysics3DSubsystem::MakeHeightFieldShape(FBody& Body, const CCollider3DComponent& Collider, const b3ShapeDef& Shape)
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
    Body.HeightField = LBox3DLibrary::MakeHeightField(*Map, Collider);
    b3CreateHeightFieldShape(b3LoadBodyId(Body.BodyId), &Shape, Body.HeightField);
}

void SPhysics3DSubsystem::MakeMeshShapes(FBody& Body, const b3ShapeDef& Shape)
{
    // The take readied what the body needs; a need it did not foresee is made here, on this thread
    MCollisions::FAssetCollision& Collision = *Collisions->Find(Body.MeshKey);
    const b3BodyId Id = b3LoadBodyId(Body.BodyId);
    const bool bTriangles = LBox3DLibrary::UsesTriangles(b3Body_GetType(Id), Shape.isSensor);
    Collision.Wanted |=
        bTriangles ? MCollisions::FAssetCollision::TrianglesPart : MCollisions::FAssetCollision::HullPart;
    if (Collision.NeedsBuild())
    {
        MCollisions::Build(Collision);
    }
    if (Collision.Part == MCollisions::FAssetCollision::MissingPart)
    {
        const CStaticMeshComponent* const Drawn = Body.Entity.FindComponent<CStaticMeshComponent>();
        const FString Part = Drawn != nullptr ? Drawn->Part : FString();
        Collisions->Report(
            Body.MeshKey, Body.Entity, FString::Format("It has no part '{}', the part its Static Mesh draws.", Part));
        return;
    }

    // Each collision piece; balls and capsules scale by the smallest axis
    const FVector Scale = Body.Transform.Scale;
    for (const MCollisions::FPiece& Piece : Collision.Pieces)
    {
        if (Piece.Hull != nullptr)
        {
            AddHullShape(Body, Piece.Hull, Shape);
            continue;
        }
        const b3Vec3 Start = LBox3DLibrary::ToMeters(Piece.Start * Scale);
        const b3Vec3 End = LBox3DLibrary::ToMeters(Piece.End * Scale);
        LBox3DLibrary::AddRoundShape(Id, Shape, Start, End, LBox3DLibrary::ToMeters(Piece.Radius * Scale.GetAbs().GetMin()));
    }
    if (!Collision.Pieces.IsEmpty())
    {
        return;
    }

    // Without pieces, a static body collides on the mesh's triangles; others on one hull
    if (bTriangles)
    {
        if (Collision.Triangles == nullptr)
        {
            Collisions->Report(Body.MeshKey, Body.Entity, "It has no triangles that are not flat.");
            return;
        }
        b3ShapeDef Triangles = Shape;
        Triangles.enableSensorEvents = false;
        b3CreateMeshShape(Id, &Triangles, Collision.Triangles, LBox3DLibrary::ToDirection(Scale));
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

void SPhysics3DSubsystem::AddHullShape(const FBody& Body, const b3HullData* Hull, const b3ShapeDef& Shape)
{
    // A hull follows the entity's scale exactly, at any scale, even a mirrored one
    b3Transform Unmoved;
    Unmoved.p = b3Vec3_zero;
    Unmoved.q = b3Quat_identity;
    const b3ShapeId Made = b3CreateTransformedHullShape(
        b3LoadBodyId(Body.BodyId), &Shape, Hull, Unmoved, LBox3DLibrary::ToDirection(Body.Transform.Scale));
    if (B3_IS_NULL(Made))
    {
        // Only this entity's scale is wrong; other entities may use the mesh
        LLogLibrary::Error(LogPhysics3D,
            "The collision of '{}' is flat at the entity's scale. Give the entity a scale above zero on every axis.",
            Body.Entity.GetName());
    }
}

CCollider3DComponent SPhysics3DSubsystem::GetScaledCollider(const CCollider3DComponent& Collider, const FVector& Scale)
{
    if (Collider.Shape == ECollider3DShape::Mesh)
    {
        return Collider;
    }
    const FVector Size = Scale.GetAbs();
    CCollider3DComponent Scaled = Collider;
    Scaled.Offset = Collider.Offset * Scale;
    switch (Collider.Shape)
    {
    case ECollider3DShape::Sphere: Scaled.Radius = Collider.Radius * Size.GetMin(); break;
    case ECollider3DShape::Box:    Scaled.Size = Collider.Size * Size; break;
    case ECollider3DShape::Capsule:
        Scaled.Radius = Collider.Radius * LMathLibrary::Min(Size.X, Size.Y);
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
