#include "Cloth/Subsystems/SClothsSubsystem.h"

#include "Assets/Meshes/Types/FMeshPose.h"
#include "Assets/Objects/MAssetLoader.h"
#include "Atmosphere/Libraries/LWindsLibrary.h"
#include "Cloth/Libraries/LClothShapesLibrary.h"
#include "Cloth/Libraries/LClothStepsLibrary.h"
#include "Cloth/Types/FClothState.h"
#include "Core/Jobs/Objects/MJobSystem.h"
#include "Physics3D/Components/CCollider3DComponent.h"
#include "Physics3D/Subsystems/SPhysics3DSubsystem.h"
#include "Rendering/Types/RenderingTypes.h"
#include "World/Clips/Components/CPoseComponent.h"
#include "World/Components/CStaticMeshComponent.h"
#include "World/Components/CTransformComponent.h"
#include "World/Objects/MSession.h"
#include "World/Objects/MWorld.h"
#include "World/Registries/MComponentRegistry.h"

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

SClothsSubsystem::SClothsSubsystem() = default;

SClothsSubsystem::~SClothsSubsystem() = default;

void SClothsSubsystem::RegisterSubsystem(MComponentRegistry& Types)
{
    FSubsystemType Type;
    Type.Group = ETickGroup::Late;
    Type.bLast = true;
    Type.UsedWith = {&LReflectionLibrary::GetStruct<CClothComponent>()};
    Types.RegisterSubsystem<SClothsSubsystem>(MoveTemp(Type));
}

void SClothsSubsystem::Initialize(MSession& Session)
{
    Loader = Session.FindSubsystem<MAssetLoader>();
    Jobs = Session.FindSubsystem<MJobSystem>();
}

void SClothsSubsystem::OnFixedUpdate(MWorld& World, float FixedDeltaTime)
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
    RunEach(Moving.Num(), [&Moving, FixedDeltaTime](int32 Index) { LClothStepsLibrary::Step(*Moving[Index], FixedDeltaTime); });
}

void SClothsSubsystem::OnUpdate(MWorld& World, float)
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
        const CTransformComponent& Transform = Cloth.Entity.GetComponent<CTransformComponent>();
        const float Share = Cloth.bRests ? 1.0f : Blend;
        TArray<FVector> Points = Cloth.Points;
        for (int32 Point = 0; Point < Points.Num(); ++Point)
        {
            Points[Point] = Cloth.Before[Point] + (Points[Point] - Cloth.Before[Point]) * Share;
        }
        const TSharedPtr<FMeshPose> Pose = MakeShared<FMeshPose>();
        Pose->Mesh = Cloth.Mesh;
        Pose->Corners = LClothShapesLibrary::MakeCorners(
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
        Shown[Index]->Entity.FindOrAddComponent<CPoseComponent>().Pose = Poses[Index];
    }
}

void SClothsSubsystem::OnOriginShifted(MWorld&, const FVector& Offset)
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

void SClothsSubsystem::AddToView(MWorld&, FSceneView& View)
{
    NextEyes.Add(View.Eye);
}

void SClothsSubsystem::FindCloths(MWorld& World)
{
    // Those that are gone, whose mesh is another one, or whose shape changed are made again
    for (int32 Index = Cloths.Num() - 1; Index >= 0; --Index)
    {
        FClothState& Cloth = *Cloths[Index];
        const FEntity Entity = Cloth.Entity;
        const CClothComponent* const Settings = Entity.IsValid() ? Entity.FindComponent<CClothComponent>() : nullptr;
        const CStaticMeshComponent* const Mesh = Settings != nullptr ? Entity.FindComponent<CStaticMeshComponent>() : nullptr;
        const bool bSame = Mesh != nullptr && Loader != nullptr && Loader->FindMeshData(Mesh->Mesh) == Cloth.Mesh
            && Settings->HeldAt == Cloth.Settings.HeldAt && Entity.GetComponent<CTransformComponent>().World.Scale.Equals(Cloth.Scale, 1.0e-3f);
        if (!bSame)
        {
            if (Entity.IsValid() && Entity.HasComponent<CPoseComponent>())
            {
                Entity.RemoveComponent<CPoseComponent>();
            }
            Cloths.RemoveAt(Index);
        }
        else
        {
            Cloth.Settings = *Settings;
        }
    }
    TArray<FEntity> Found;
    World.Each<CClothComponent, CStaticMeshComponent, CTransformComponent>(
        [this, &Found](FEntity Entity, const CClothComponent&, const CStaticMeshComponent&, const CTransformComponent&)
    {
        if (!Cloths.ContainsByPredicate([Entity](const TUniquePtr<FClothState>& Each) { return Each->Entity == Entity; }))
        {
            Found.Add(Entity);
        }
    });
    for (const FEntity Entity : Found)
    {
        const FAssetId Id = Entity.GetComponent<CStaticMeshComponent>().Mesh;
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
        const CTransformComponent& Transform = Entity.GetComponent<CTransformComponent>();
        TUniquePtr<FClothState>& Cloth = Cloths.Emplace(MakeUnique<FClothState>());
        Cloth->Entity = Entity;
        Cloth->Place = GetPlace(Transform.World);
        Cloth->PlaceBefore = Cloth->Place;
        Cloth->Teleports = Transform.Teleports;
        MakeShape(*Cloth, Data, Entity.GetComponent<CClothComponent>(), Transform.World.Scale);
    }
}

void SClothsSubsystem::MakeShape(FClothState& Cloth, const TSharedPtr<const FMeshData>& Data, const CClothComponent& Settings, const FVector& Scale)
{
    Cloth.Mesh = Data;
    Cloth.Settings = Settings;
    Cloth.Scale = Scale;
    TResult<FClothShape> Shape = LClothShapesLibrary::Make(*Data, Scale, Settings.HeldAt);
    if (Shape.IsError())
    {
        LLogLibrary::Warning(LogCloth, "'{}' does not move as cloth: {}", Cloth.Entity.GetName(), Shape.GetError().Message);
        return;
    }
    Cloth.Shape = MoveTemp(Shape.GetValue());
    if (Settings.HeldAt == EClothHold::Model && !Cloth.Shape.Free.Contains(0.0f))
    {
        LLogLibrary::Warning(LogCloth, "'{}' falls down: its Cloth is held at Model, but no material of its mesh has the custom property ClothHeld.", Cloth.Entity.GetName());
    }
    LClothStepsLibrary::Reset(Cloth);
}

bool SClothsSubsystem::Prepare(MWorld& World, FClothState& Cloth) const
{
    if (Cloth.Points.IsEmpty())
    {
        return false;
    }
    const CTransformComponent& Transform = Cloth.Entity.GetComponent<CTransformComponent>();
    const FTransform Last = Cloth.Place;
    Cloth.Place = GetPlace(Transform.World);
    Cloth.PlaceBefore = Last;
    float Closest = Eyes.IsEmpty() ? 0.0f : 1.0e9f;
    for (const FVector& Eye : Eyes)
    {
        Closest = LMathLibrary::Min(Closest, (Eye - Cloth.Place.Location).Length());
    }
    Cloth.bRests = !Cloth.Entity.IsActive() || Closest > Cloth.Settings.RestsBeyond;

    // At rest, and through a portal, it goes along as it is
    if ((Cloth.bRests && !(Last == Cloth.Place)) || Cloth.Teleports != Transform.Teleports)
    {
        LClothStepsLibrary::Carry(Cloth, Last, Cloth.Place);
        Cloth.PlaceBefore = Cloth.Place;
        Cloth.Teleports = Transform.Teleports;
    }
    if (Cloth.bRests)
    {
        return false;
    }
    Cloth.bShown = false;
    Cloth.Air = LWindsLibrary::GetVelocity(World, Cloth.Place.Location) * Cloth.Settings.WindShare;

    // The colliders around it that it can stay out of
    Cloth.Bodies.SetNum(0);
    SPhysics3DSubsystem* const Physics = Cloth.Settings.bCollides ? World.FindSubsystem<SPhysics3DSubsystem>() : nullptr;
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
    for (const FEntity Entity : Physics->OverlapBox((Min + Max) * 0.5f, Max - Min + FVector::One() * (2.0f * CloseBy), FQuat()))
    {
        const CCollider3DComponent* const Found = Entity.FindComponent<CCollider3DComponent>();
        const CTransformComponent* const Where = Entity.FindComponent<CTransformComponent>();
        if (Found == nullptr || Where == nullptr || Entity == Cloth.Entity)
        {
            continue;
        }
        const CCollider3DComponent Collider = SPhysics3DSubsystem::GetScaledCollider(*Found, Where->World.Scale);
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
            Body.HalfLength = LMathLibrary::Max(Collider.Height * 0.5f - Collider.Radius, 0.0f);
            break;
        default: continue;
        }
        Cloth.Bodies.Add(Body);
    }
    return true;
}

void SClothsSubsystem::RunEach(int32 Count, const TFunction<void(int32)>& Work) const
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
