#include "Blockout/MBlockout.h"

#include "Assets/MAssetLoader.h"
#include "Blockout/Library/FBlockoutMeshes.h"
#include "Components/Data/Components.h"
#include "Components/Library/FGeneratedChildren.h"
#include "Components/MComponentRegistry.h"
#include "Jobs/MJobSystem.h"
#include "Physics3D/Components/Physics3DComponents.h"
#include "World/MSession.h"

MBlockout::~MBlockout() = default;

void MBlockout::RegisterSubsystem(MComponentRegistry& Types)
{
    FSubsystemType Type;
    Type.Group = ETickGroup::PrePhysics;
    Type.UsedWith = {&FReflection::GetStruct<FBlockoutMeshComponent>()};
    Type.bInEditor = true;
    Types.RegisterSubsystem<MBlockout>(MoveTemp(Type));
}

void MBlockout::Initialize(MSession& Session)
{
    Jobs = Session.FindSubsystem<MJobSystem>();
    Loader = Session.FindSubsystem<MAssetLoader>();
}

void MBlockout::OnStart(MWorld& World)
{
    Changes = World.WatchChanges<FBlockoutMeshComponent>();
    Refresh(World);

    // Floors must be there before anything falls through them; later changes come as they are built
    ShowFinished(true);
    static_cast<void>(World.TakeChanges(Changes));
}

void MBlockout::OnUpdate(MWorld& World, float)
{
    ShowFinished();
    if (!World.TakeChanges(Changes).IsEmpty())
    {
        Refresh(World);
    }
}

void MBlockout::OnEditUpdate(MWorld& World, float)
{
    Refresh(World);
    ShowFinished();
}

bool MBlockout::IsLoading() const
{
    return Meshes.ContainsByPredicate([](const FMade& Made)
    {
        return Made.Pieces.IsValid() && Made.Pieces->IsBuilding();
    });
}

void MBlockout::Refresh(MWorld& World)
{
    TArray<MEntity> Entities;
    World.Each<FBlockoutMeshComponent>([&Entities](MEntity Entity, const FBlockoutMeshComponent&)
    {
        if (Entity.IsActive() && Entity.HasComponent<FTransformComponent>())
        {
            Entities.Add(Entity);
        }
    });
    for (int32 Index = Meshes.Num() - 1; Index >= 0; --Index)
    {
        const MEntity Entity = Meshes[Index].Entity;
        if (Entities.Contains(Entity))
        {
            continue;
        }
        if (Entity.IsValid())
        {
            FGeneratedChildren::DestroyAll(Entity);
        }
        Meshes.RemoveAt(Index);
    }
    for (const MEntity Entity : Entities)
    {
        FMade* Made = Meshes.FindByPredicate([Entity](const FMade& Each)
        {
            return Each.Entity == Entity;
        });
        const FBlockoutMeshComponent& Values = Entity.GetComponent<FBlockoutMeshComponent>();
        if (Made != nullptr && Made->Values == Values)
        {
            continue;
        }
        if (Made == nullptr)
        {
            Made = &Meshes.Emplace();
            Made->Entity = Entity;
        }
        Made->Values = Values;
        SetPieces(*Made);
    }
}

void MBlockout::SetPieces(FMade& Made) const
{
    if (Loader == nullptr)
    {
        return;
    }
    if (!Made.Pieces.IsValid())
    {
        Made.Pieces = MakeUnique<MMeshPartition>(Jobs, *Loader);
    }
    Made.Materials = FBlockoutMeshes::GetMaterials(Made.Values.Solid);
    TArray<FMeshPiece> Pieces;
    for (const FAssetId Material : Made.Materials)
    {
        FMeshPiece Piece;
        Piece.Key = FBlockoutMeshes::GetKey(Made.Values.Solid, Material);
        Pieces.Add(Piece);
    }
    const TSharedPtr<const FBlockoutSolid> Shared = MakeShared<const FBlockoutSolid>(Made.Values.Solid);
    Made.Pieces->SetPieces(Pieces, [Shared, Materials = Made.Materials](int32 Piece)
    {
        return FBlockoutMeshes::Build(*Shared, Materials[Piece]);
    });
    for (const MEntity Child : FGeneratedChildren::Gather(Made.Entity))
    {
        if (Child.GetComponent<FGeneratedComponent>().Key >= static_cast<uint64>(Pieces.Num()))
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

void MBlockout::ShowFinished(bool bWait)
{
    for (const FMade& Made : Meshes)
    {
        if (!Made.Pieces.IsValid() || !Made.Entity.IsValid())
        {
            continue;
        }
        if (bWait)
        {
            Made.Pieces->Finish();
            for (int32 Piece = 0; Piece < Made.Pieces->Num(); ++Piece)
            {
                ShowPiece(Made, Piece);
            }
            continue;
        }
        for (const int32 Piece : Made.Pieces->Update())
        {
            ShowPiece(Made, Piece);
        }
    }
}

void MBlockout::ShowPiece(const FMade& Made, int32 Piece)
{
    const MEntity Child = FGeneratedChildren::FindOrMake(
        Made.Entity, static_cast<uint64>(Piece), FString::Format("{} Mesh {}", Made.Entity.GetName(), Piece));
    const FBlockoutMeshComponent& Values = Made.Values;
    const FAssetId Mesh = Made.Pieces->GetMesh(Piece);
    const FAssetId Own = Made.Materials[Piece];
    if (!Child.HasComponent<FStaticMeshComponent>())
    {
        Child.AddComponent<FStaticMeshComponent>();
    }
    Child.SetIfChanged(&FStaticMeshComponent::Mesh, Mesh);
    Child.SetIfChanged(&FStaticMeshComponent::Material, Own.IsValid() ? Own : Values.Material);
    Child.SetIfChanged(&FStaticMeshComponent::bCastShadows, Values.bCastShadows);

    // An edited world has no bodies on it
    if (!Values.bCollides || Child.GetWorld()->GetType() == EWorldType::Edit)
    {
        if (Child.HasComponent<FCollider3DComponent>())
        {
            Child.RemoveComponent<FCollider3DComponent>();
        }
        return;
    }
    FCollider3DComponent Wanted;
    Wanted.Shape = ECollider3DShape::Mesh;
    Wanted.Mesh = Mesh;
    Wanted.Friction = Values.Friction;
    const FCollider3DComponent* const Had = Child.FindComponent<FCollider3DComponent>();
    if (Had == nullptr)
    {
        Child.AddComponent(Wanted);
    }
    else if (*Had != Wanted)
    {
        Child.EditComponent<FCollider3DComponent>() = Wanted;
    }
}
