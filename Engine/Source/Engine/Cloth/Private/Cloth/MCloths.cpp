#include "Cloth/MCloths.h"

#include "Assets/MAssetLoader.h"
#include "Atmosphere/Library/FWinds.h"
#include "Clips/Components/ClipComponents.h"
#include "Cloth/Data/FClothState.h"
#include "Cloth/Library/FClothShapes.h"
#include "Cloth/Library/FClothSteps.h"
#include "Components/Data/Components.h"
#include "Components/MComponentRegistry.h"
#include "Jobs/MJobSystem.h"
#include "Meshes/Data/FMeshPose.h"
#include "Physics3D/Components/Physics3DComponents.h"
#include "Physics3D/MPhysics3D.h"
#include "Rendering/RenderingTypes.h"
#include "World/MSession.h"
#include "World/MWorld.h"

static constexpr FLogCategory LogCloth = FLogCategory("Cloth");

// How far around a cloth colliders count as close, in centimeters: more than it moves in a step
static constexpr float CloseBy = 30.0f;

// The transform of an entity without its scale, which the shape of a cloth has already
static FTransform GetPlace(const FTransform& Transform)
{
    FTransform Place = Transform;
    Place.Scale = FVector::One();
    return Place;
}

MCloths::MCloths() = default;

MCloths::~MCloths() = default;

void MCloths::RegisterSubsystem(MComponentRegistry& Types)
{
    FSubsystemType Type;
    Type.Group = ETickGroup::Late;
    Type.bLast = true;
    Type.UsedWith = {&FReflection::GetStruct<FClothComponent>()};
    Types.RegisterSubsystem<MCloths>(MoveTemp(Type));
}

void MCloths::Initialize(MSession& Session)
{
    Loader = Session.FindSubsystem<MAssetLoader>();
    Jobs = Session.FindSubsystem<MJobSystem>();
}

void MCloths::OnFixedUpdate(MWorld& World, float FixedDeltaTime)
{
    ENGINE_TRACE_SCOPE("Cloth.Move");
    FindCloths(World);
    TArray<FClothState*> Moving;
    for (const TUniquePtr<FClothState>& Cloth : Cloths)
    {
        if (Prepare(World, *Cloth))
        {
            Moving.Add(Cloth.Get());
        }
    }
    ENGINE_TRACE_COUNTER("Cloth.Moving", Moving.Num());
    RunEach(Moving.Num(), [&Moving, FixedDeltaTime](int32 Index) { FClothSteps::Step(*Moving[Index], FixedDeltaTime); });
}

void MCloths::OnUpdate(MWorld& World, float)
{
    ENGINE_TRACE_SCOPE("Cloth.Show");
    Eyes = MoveTemp(NextEyes);
    NextEyes.SetNum(0);
    TArray<FClothState*> Shown;
    for (const TUniquePtr<FClothState>& Cloth : Cloths)
    {
        if (Cloth->Entity.IsValid() && !Cloth->Points.IsEmpty() && !Cloth->bShown)
        {
            Shown.Add(Cloth.Get());
        }
    }
    TArray<TSharedPtr<const FMeshPose>> Poses;
    Poses.SetNum(Shown.Num());
    const float Blend = World.GetDrawnBlend();
    RunEach(Shown.Num(), [&Shown, &Poses, Blend](int32 Index)
    {
        // Between the last two steps, as the entity itself is drawn
        const FClothState& Cloth = *Shown[Index];
        const FTransformComponent& Transform = Cloth.Entity.GetComponent<FTransformComponent>();
        const float Share = Cloth.bRests ? 1.0f : Blend;
        TArray<FVector> Points = Cloth.Points;
        for (int32 Point = 0; Point < Points.Num(); ++Point)
        {
            Points[Point] = Cloth.Before[Point] + (Points[Point] - Cloth.Before[Point]) * Share;
        }
        const TSharedPtr<FMeshPose> Pose = MakeShared<FMeshPose>();
        Pose->Mesh = Cloth.Mesh;
        Pose->Corners = FClothShapes::MakeCorners(
            Cloth.Shape, Points, Transform.bMoved && !Cloth.bRests ? FTransform::Blend(Transform.PreviousWorld, Transform.World, Blend) : Transform.World);
        Pose->BoundsMin = Pose->Corners[0].Position;
        Pose->BoundsMax = Pose->Corners[0].Position;
        for (const FPosedCorner& Corner : Pose->Corners)
        {
            Pose->BoundsMin = FVector::Min(Pose->BoundsMin, Corner.Position);
            Pose->BoundsMax = FVector::Max(Pose->BoundsMax, Corner.Position);
        }
        Poses[Index] = Pose;
    });
    for (int32 Index = 0; Index < Shown.Num(); ++Index)
    {
        Shown[Index]->bShown = Shown[Index]->bRests;
        Shown[Index]->Entity.FindOrAddComponent<FPoseComponent>().Pose = Poses[Index];
    }
}

void MCloths::OnOriginShifted(MWorld&, const FVector& Offset)
{
    const auto Shift = [&Offset](TArray<FVector>& Points)
    {
        for (FVector& Point : Points)
        {
            Point = Point - Offset;
        }
    };
    for (const TUniquePtr<FClothState>& Cloth : Cloths)
    {
        Shift(Cloth->Points);
        Shift(Cloth->Before);
        Cloth->Place.Location = Cloth->Place.Location - Offset;
        Cloth->PlaceBefore.Location = Cloth->PlaceBefore.Location - Offset;
    }
    Shift(Eyes);
    Shift(NextEyes);
}

void MCloths::AddToView(MWorld&, FSceneView& View)
{
    NextEyes.Add(View.Eye);
}

void MCloths::FindCloths(MWorld& World)
{
    // Those that are gone, whose mesh is another one, or whose shape changed are made again
    for (int32 Index = Cloths.Num() - 1; Index >= 0; --Index)
    {
        FClothState& Cloth = *Cloths[Index];
        const MEntity Entity = Cloth.Entity;
        const FClothComponent* const Settings = Entity.IsValid() ? Entity.FindComponent<FClothComponent>() : nullptr;
        const FStaticMeshComponent* const Mesh = Settings != nullptr ? Entity.FindComponent<FStaticMeshComponent>() : nullptr;
        const bool bSame = Mesh != nullptr && Loader != nullptr && Loader->FindMeshData(Mesh->Mesh) == Cloth.Mesh
            && Settings->HeldAt == Cloth.Settings.HeldAt && Entity.GetComponent<FTransformComponent>().World.Scale.Equals(Cloth.Scale, 1.0e-3f);
        if (!bSame)
        {
            if (Entity.IsValid() && Entity.HasComponent<FPoseComponent>())
            {
                Entity.RemoveComponent<FPoseComponent>();
            }
            Cloths.RemoveAt(Index);
        }
        else
        {
            Cloth.Settings = *Settings;
        }
    }
    TArray<MEntity> Found;
    World.Each<FClothComponent, FStaticMeshComponent, FTransformComponent>(
        [this, &Found](MEntity Entity, const FClothComponent&, const FStaticMeshComponent&, const FTransformComponent&)
    {
        if (!Cloths.ContainsByPredicate([Entity](const TUniquePtr<FClothState>& Each) { return Each->Entity == Entity; }))
        {
            Found.Add(Entity);
        }
    });
    for (const MEntity Entity : Found)
    {
        const FAssetId Id = Entity.GetComponent<FStaticMeshComponent>().Mesh;
        if (Loader == nullptr || !Id.IsValid())
        {
            continue;
        }
        const TSharedPtr<const FMeshData> Data = Loader->FindMeshData(Id);
        if (!Data.IsValid())
        {
            Loader->RequestMeshData(Id);
            continue;
        }
        const FTransformComponent& Transform = Entity.GetComponent<FTransformComponent>();
        TUniquePtr<FClothState>& Cloth = Cloths.Emplace(MakeUnique<FClothState>());
        Cloth->Entity = Entity;
        Cloth->Place = GetPlace(Transform.World);
        Cloth->PlaceBefore = Cloth->Place;
        Cloth->Teleports = Transform.Teleports;
        MakeShape(*Cloth, Data, Entity.GetComponent<FClothComponent>(), Transform.World.Scale);
    }
}

void MCloths::MakeShape(FClothState& Cloth, const TSharedPtr<const FMeshData>& Data, const FClothComponent& Settings, const FVector& Scale)
{
    Cloth.Mesh = Data;
    Cloth.Settings = Settings;
    Cloth.Scale = Scale;
    TResult<FClothShape> Shape = FClothShapes::Make(*Data, Scale, Settings.HeldAt);
    if (Shape.IsError())
    {
        FLog::Warning(LogCloth, "'{}' does not move as cloth: {}", Cloth.Entity.GetName(), Shape.GetError().Message);
        return;
    }
    Cloth.Shape = MoveTemp(Shape.GetValue());
    if (Settings.HeldAt == EClothHold::Model && !Cloth.Shape.Free.Contains(0.0f))
    {
        FLog::Warning(LogCloth, "'{}' falls down: its Cloth is held at Model, but no material of its mesh has the custom property ClothHeld.", Cloth.Entity.GetName());
    }
    FClothSteps::Reset(Cloth);
}

bool MCloths::Prepare(MWorld& World, FClothState& Cloth) const
{
    if (Cloth.Points.IsEmpty())
    {
        return false;
    }
    const FTransformComponent& Transform = Cloth.Entity.GetComponent<FTransformComponent>();
    const FTransform Last = Cloth.Place;
    Cloth.Place = GetPlace(Transform.World);
    Cloth.PlaceBefore = Last;
    float Closest = Eyes.IsEmpty() ? 0.0f : 1.0e9f;
    for (const FVector& Eye : Eyes)
    {
        Closest = FMath::Min(Closest, (Eye - Cloth.Place.Location).Length());
    }
    Cloth.bRests = !Cloth.Entity.IsActive() || Closest > Cloth.Settings.RestsBeyond;

    // At rest, and through a portal, it goes along as it is
    if ((Cloth.bRests && !(Last == Cloth.Place)) || Cloth.Teleports != Transform.Teleports)
    {
        FClothSteps::Carry(Cloth, Last, Cloth.Place);
        Cloth.PlaceBefore = Cloth.Place;
        Cloth.Teleports = Transform.Teleports;
    }
    if (Cloth.bRests)
    {
        return false;
    }
    Cloth.bShown = false;
    Cloth.Air = FWinds::GetVelocity(World, Cloth.Place.Location) * Cloth.Settings.WindShare;

    // The colliders around it that it can stay out of
    Cloth.Bodies.SetNum(0);
    MPhysics3D* const Physics = Cloth.Settings.bCollides ? World.FindSubsystem<MPhysics3D>() : nullptr;
    if (Physics == nullptr)
    {
        return true;
    }
    FVector Min = Cloth.Points[0];
    FVector Max = Cloth.Points[0];
    for (const FVector& Point : Cloth.Points)
    {
        Min = FVector::Min(Min, Point);
        Max = FVector::Max(Max, Point);
    }
    for (const MEntity Entity : Physics->OverlapBox((Min + Max) * 0.5f, Max - Min + FVector::One() * (2.0f * CloseBy), FQuat()))
    {
        const FCollider3DComponent* const Found = Entity.FindComponent<FCollider3DComponent>();
        const FTransformComponent* const Where = Entity.FindComponent<FTransformComponent>();
        if (Found == nullptr || Where == nullptr || Entity == Cloth.Entity)
        {
            continue;
        }
        const FCollider3DComponent Collider = MPhysics3D::GetScaledCollider(*Found, Where->World.Scale);
        FClothBody Body;
        Body.Now = GetPlace(Where->World);
        Body.Before = Where->bMoved ? GetPlace(Where->PreviousWorld) : Body.Now;
        Body.Now.Location = Body.Now.TransformPosition(Collider.Offset);
        Body.Before.Location = Body.Before.TransformPosition(Collider.Offset);
        switch (Collider.Shape)
        {
        case ECollider3DShape::Sphere: Body.Radius = Collider.Radius; break;
        case ECollider3DShape::Box:    Body.HalfSize = Collider.Size * 0.5f; break;
        case ECollider3DShape::Capsule:
            Body.Radius = Collider.Radius;
            Body.HalfLength = FMath::Max(Collider.Height * 0.5f - Collider.Radius, 0.0f);
            break;
        default: continue;
        }
        Cloth.Bodies.Add(Body);
    }
    return true;
}

void MCloths::RunEach(int32 Count, const TFunction<void(int32)>& Work) const
{
    const auto Run = [&Work](int32 Begin, int32 End, int32)
    {
        for (int32 Index = Begin; Index < End; ++Index)
        {
            Work(Index);
        }
    };
    if (Jobs != nullptr)
    {
        Jobs->ParallelFor(Count, 1, Run);
    }
    else
    {
        Run(0, Count, 0);
    }
}
