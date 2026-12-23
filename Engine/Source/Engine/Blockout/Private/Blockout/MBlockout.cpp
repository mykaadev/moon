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
    ShowFinished(true);
    static_cast<void>(World.TakeChanges(Changes));
}

void MBlockout::OnFixedUpdate(MWorld& World, float)
{
    // What came since the last frame must be solid before the physics takes its step
    if (!World.TakeChanges(Changes).IsEmpty())
    {
        Refresh(World);
        ShowFinished();
    }
}

void MBlockout::OnUpdate(MWorld& World, float)
{
    if (!World.TakeChanges(Changes).IsEmpty())
    {
        Refresh(World);
    }
    ShowFinished();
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
        return Made.Next.Meshes.IsValid() || (Made.Shown.Meshes.IsValid() && Made.Shown.Meshes->IsBuilding());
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
    const TArray<FAssetId> Materials = FBlockoutMeshes::GetMaterials(Made.Values.Solid);
    const bool bSameMaterials = Made.Shown.Meshes.IsValid() && Made.Shown.Materials == Materials;
    if (bSameMaterials)
    {
        Made.Next = FPieces();
    }
    else if (!Made.Next.Meshes.IsValid() || Made.Next.Materials != Materials)
    {
        // A piece never changes its material, as its last mesh has the faces of the old one until the new mesh is built
        Made.Next.Materials = Materials;
        Made.Next.Meshes = MakeUnique<MMeshPartition>(Jobs, *Loader);
    }
    TArray<FMeshPiece> Pieces;
    for (const FAssetId Material : Materials)
    {
        FMeshPiece Piece;
        Piece.Key = FBlockoutMeshes::GetKey(Made.Values.Solid, Material);
        Pieces.Add(Piece);
    }
    const TSharedPtr<const FBlockoutSolid> Shared = MakeShared<const FBlockoutSolid>(Made.Values.Solid);
    const FPieces& Changed = bSameMaterials ? Made.Shown : Made.Next;
    Changed.Meshes->SetPieces(Pieces, [Shared, Materials](int32 Piece)
    {
        return FBlockoutMeshes::Build(*Shared, Materials[Piece]);
    });

    // What needs no new mesh, such as the friction, changes at once
    ShowAll(Made);
}

void MBlockout::ShowFinished(bool bWait)
{
    for (FMade& Made : Meshes)
    {
        if (!Made.Entity.IsValid())
        {
            continue;
        }
        if (Made.Next.Meshes.IsValid())
        {
            // A floor must be there before anything falls through it; later changes come as they are built
            const bool bNewFloor = !Made.Shown.Meshes.IsValid() && Collides(Made);
            if (bWait || bNewFloor)
            {
                Made.Next.Meshes->Finish();
            }
            (void)Made.Next.Meshes->Update();
            if (Made.Next.Meshes->HasEveryMesh())
            {
                ShowNext(Made);
            }
            continue;
        }
        if (Made.Shown.Meshes.IsValid())
        {
            for (const int32 Piece : Made.Shown.Meshes->Update())
            {
                ShowPiece(Made, Piece);
            }
        }
    }
}

void MBlockout::ShowNext(FMade& Made)
{
    // The old meshes stay until the children show the new ones
    const FPieces Old = MoveTemp(Made.Shown);
    Made.Shown = MoveTemp(Made.Next);
    Made.Next = FPieces();
    for (const MEntity Child : FGeneratedChildren::Gather(Made.Entity))
    {
        if (Child.GetComponent<FGeneratedComponent>().Key >= static_cast<uint64>(Made.Shown.Meshes->Num()))
        {
            Child.Destroy();
        }
    }
    ShowAll(Made);
}

void MBlockout::ShowAll(const FMade& Made)
{
    for (int32 Piece = 0; Piece < Made.Shown.Materials.Num(); ++Piece)
    {
        ShowPiece(Made, Piece);
    }
}

bool MBlockout::Collides(const FMade& Made)
{
    // An edited world has no bodies on it
    return Made.Values.bCollides && Made.Entity.GetWorld()->GetType() != EWorldType::Edit;
}

void MBlockout::ShowPiece(const FMade& Made, int32 Piece)
{
    const MEntity Child = FGeneratedChildren::FindOrMake(
        Made.Entity, static_cast<uint64>(Piece), FString::Format("{} Mesh {}", Made.Entity.GetName(), Piece));
    const FBlockoutMeshComponent& Values = Made.Values;
    const FAssetId Mesh = Made.Shown.Meshes->GetMesh(Piece);
    const FAssetId Own = Made.Shown.Materials[Piece];
    if (!Child.HasComponent<FStaticMeshComponent>())
    {
        Child.AddComponent<FStaticMeshComponent>();
    }
    Child.SetIfChanged(&FStaticMeshComponent::Mesh, Mesh);
    Child.SetIfChanged(&FStaticMeshComponent::Material, Own.IsValid() ? Own : Values.Material);
    Child.SetIfChanged(&FStaticMeshComponent::bCastShadows, Values.bCastShadows);
    if (!Collides(Made))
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
