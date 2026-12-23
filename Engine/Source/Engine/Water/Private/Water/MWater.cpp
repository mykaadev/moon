#include "Water/MWater.h"

#include "Assets/MAssetLoader.h"
#include "Components/Data/Components.h"
#include "Components/Library/FGeneratedChildren.h"
#include "Components/MComponentRegistry.h"
#include "Jobs/MJobSystem.h"
#include "Misc/Library/FHash.h"
#include "World/MSession.h"

/** How far the pieces of a spline may stray from its curve, in centimeters */
static constexpr float SplineError = 3.0f;

MWater::~MWater() = default;

void MWater::RegisterSubsystem(MComponentRegistry& Types)
{
    FSubsystemType Type;
    Type.Group = ETickGroup::PrePhysics;
    Type.UsedWith = {&FReflection::GetStruct<FWaterComponent>()};
    Type.bInEditor = true;
    Types.RegisterSubsystem<MWater>(MoveTemp(Type));
}

void MWater::Initialize(MSession& Session)
{
    Jobs = Session.FindSubsystem<MJobSystem>();
    Loader = Session.FindSubsystem<MAssetLoader>();
}

void MWater::OnStart(MWorld& World)
{
    Changes = World.WatchChanges<FWaterComponent, FSplineComponent>();
    Refresh(World);
    ShowFinished();
    static_cast<void>(World.TakeChanges(Changes));
}

void MWater::OnUpdate(MWorld& World, float)
{
    ShowFinished();
    if (!World.TakeChanges(Changes).IsEmpty())
    {
        Refresh(World);
    }
}

void MWater::OnEditUpdate(MWorld& World, float)
{
    Refresh(World);
    ShowFinished();
}

bool MWater::IsLoading() const
{
    return Waters.ContainsByPredicate([](const FMade& Made)
    {
        return Made.Pieces.IsValid() && Made.Pieces->IsBuilding();
    });
}

TOptional<FWaterSurface> MWater::FindSurface(const FVector& Point) const
{
    TOptional<FWaterSurface> Best;
    for (const FMade& Made : Waters)
    {
        const FWaterBody* const Body = Made.Values.Body.Get();
        if (Body == nullptr || !Made.Source.IsValid() || !Made.Entity.IsValid())
        {
            continue;
        }
        const FTransform Space = Made.Entity.ComputeWorldTransform();
        const FVector Local = Space.InverseTransformPosition(Point);
        FWaterSurface Found;
        if (!Body->FindSurface(*Made.Source, FVector2(Local.X, Local.Y), Found))
        {
            continue;
        }
        Found.Location = Space.TransformPosition(Found.Location + FVector(0.0f, 0.0f, Made.Values.Level));
        Found.Normal = Space.Rotation.RotateVector(Found.Normal);
        Found.Velocity = Space.Rotation.RotateVector(Found.Velocity);

        // The lowest surface over the point is that of the water it is in; else the highest below it
        const float Over = Found.Location.Z - Point.Z;
        const float Had = Best.IsSet() ? Best.GetValue().Location.Z - Point.Z : 0.0f;
        const bool bNearer = Over >= 0.0f ? Had < 0.0f || Over < Had : Had < 0.0f && Over > Had;
        if (!Best.IsSet() || bNearer)
        {
            Best = Found;
        }
    }
    return Best;
}

float MWater::GetDepth(const FVector& Point) const
{
    const TOptional<FWaterSurface> Surface = FindSurface(Point);
    return Surface.IsSet() ? FMath::Max(Surface.GetValue().Location.Z - Point.Z, 0.0f) : 0.0f;
}

void MWater::Refresh(MWorld& World)
{
    TArray<MEntity> Entities;
    World.Each<FWaterComponent>([&Entities](MEntity Entity, const FWaterComponent&)
    {
        if (Entity.IsActive() && Entity.HasComponent<FTransformComponent>())
        {
            Entities.Add(Entity);
        }
    });
    for (int32 Index = Waters.Num() - 1; Index >= 0; --Index)
    {
        const MEntity Entity = Waters[Index].Entity;
        if (Entities.Contains(Entity))
        {
            continue;
        }
        if (Entity.IsValid())
        {
            FGeneratedChildren::DestroyAll(Entity);
        }
        Waters.RemoveAt(Index);
    }
    for (const MEntity Entity : Entities)
    {
        FMade* Made = Waters.FindByPredicate([Entity](const FMade& Each)
        {
            return Each.Entity == Entity;
        });
        const FWaterComponent& Values = Entity.GetComponent<FWaterComponent>();
        const FSplineComponent* const Found = Entity.FindComponent<FSplineComponent>();
        const FSplineComponent Spline = Found != nullptr ? *Found : FSplineComponent();
        if (Made != nullptr && Made->Values == Values && Made->Spline == Spline)
        {
            continue;
        }
        if (Made == nullptr)
        {
            Made = &Waters.Emplace();
            Made->Entity = Entity;
        }
        Made->Values = Values;
        Made->Spline = Spline;
        SetPieces(*Made);
    }
}

void MWater::SetPieces(FMade& Made) const
{
    if (Loader == nullptr)
    {
        return;
    }
    if (!Made.Pieces.IsValid())
    {
        Made.Pieces = MakeUnique<MMeshPartition>(Jobs, *Loader);
    }
    FWaterSource Source;
    Source.Spline = MSplinePath(Made.Spline, FTransform(), SplineError);
    Source.Flow = Made.Values.Look.Flow;
    Made.Source = MakeShared<const FWaterSource>(MoveTemp(Source));
    TArray<FMeshPiece> Pieces;
    if (const FWaterBody* const Body = Made.Values.Body.Get())
    {
        Pieces = Body->GetPieces(*Made.Source);
    }
    Made.Origins.Clear();
    for (const FMeshPiece& Piece : Pieces)
    {
        Made.Origins.Add(Piece.Origin);
    }
    const FMeshMaterial Material = MakeMaterial(Made.Values);
    const FWaterLook& Look = Material.Water;
    const TArray<float> Looks = {
        Material.Roughness, Look.Clearness, Look.WaveHeight, Look.WaveLength, Look.Flow, Look.Foam};
    Made.Pieces->SetMaterials({Material}, FHash::Floats(FMath::BitCast<uint32>(Made.Values.Color), Looks));
    Made.Pieces->SetPieces(Pieces, [Body = Made.Values.Body, Shared = Made.Source](int32 Piece)
    {
        return Body.Get()->MakePiece(*Shared, Piece);
    });

    // A piece keeps its mesh where only its place changed; those that are no more go
    for (const MEntity Child : FGeneratedChildren::Gather(Made.Entity))
    {
        const uint64 Key = Child.GetComponent<FGeneratedComponent>().Key;
        if (Key >= static_cast<uint64>(Pieces.Num()))
        {
            Child.Destroy();
        }
    }
    for (int32 Piece = 0; Piece < Pieces.Num(); ++Piece)
    {
        if (Made.Pieces->GetMesh(Piece).IsValid())
        {
            ShowPiece(Made, Piece);
        }
    }
}

void MWater::ShowFinished()
{
    for (const FMade& Made : Waters)
    {
        if (!Made.Pieces.IsValid() || !Made.Entity.IsValid())
        {
            continue;
        }
        for (const int32 Piece : Made.Pieces->Update())
        {
            ShowPiece(Made, Piece);
        }
    }
}

void MWater::ShowPiece(const FMade& Made, int32 Piece)
{
    const MEntity Child = FGeneratedChildren::FindOrMake(
        Made.Entity, static_cast<uint64>(Piece), FString::Format("{} Surface {}", Made.Entity.GetName(), Piece));
    const FVector Place = Made.Origins[Piece] + FVector(0.0f, 0.0f, Made.Values.Level);
    if (Child.GetComponent<FTransformComponent>().Local.Location != Place)
    {
        Child.EditComponent<FTransformComponent>().Local.Location = Place;
    }
    const FAssetId Mesh = Made.Pieces->GetMesh(Piece);
    if (Child.HasComponent<FStaticMeshComponent>())
    {
        Child.SetIfChanged(&FStaticMeshComponent::Mesh, Mesh);
    }
    else
    {
        Child.AddComponent<FStaticMeshComponent>().Mesh = Mesh;
    }
}

FMeshMaterial MWater::MakeMaterial(const FWaterComponent& Values)
{
    FMeshMaterial Material;
    Material.Kind = EMaterialKind::Water;
    Material.BaseColor = FLinearColor::FromColor(Values.Color);
    Material.Roughness = Values.Roughness;
    Material.Water = Values.Look;
    return Material;
}
