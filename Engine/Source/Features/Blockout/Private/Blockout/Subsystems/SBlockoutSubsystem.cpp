#include "Blockout/Subsystems/SBlockoutSubsystem.h"

#include "Assets/Objects/MAssetLoader.h"
#include "Blockout/Components/CBlockoutMeshComponent.h"
#include "Blockout/Libraries/LBlockoutMeshesLibrary.h"
#include "Core/Jobs/Objects/MJobSystem.h"
#include "Physics3D/Components/CCollider3DComponent.h"
#include "World/Components/CGeneratedComponent.h"
#include "World/Components/CStaticMeshComponent.h"
#include "World/Components/CTransformComponent.h"
#include "World/Libraries/LGeneratedChildrenLibrary.h"
#include "World/Objects/MSession.h"
#include "World/Registries/MComponentRegistry.h"

SBlockoutSubsystem::~SBlockoutSubsystem() = default;

void SBlockoutSubsystem::RegisterSubsystem(MComponentRegistry& Types)
{
    FSubsystemType Type;
    Type.Group = ETickGroup::PrePhysics;
    Type.UsedWith = {&LReflectionLibrary::GetStruct<CBlockoutMeshComponent>()};
    Type.bInEditor = true;
    Types.RegisterSubsystem<SBlockoutSubsystem>(MoveTemp(Type));
}

void SBlockoutSubsystem::Initialize(MSession& Session)
{
    Jobs = Session.FindSubsystem<MJobSystem>();
    Loader = Session.FindSubsystem<MAssetLoader>();
}

void SBlockoutSubsystem::OnStart(MWorld& World)
{
    Changes = World.WatchChanges<CBlockoutMeshComponent>();
    Refresh(World);
    ShowFinished(true);
    static_cast<void>(World.TakeChanges(Changes));
}

void SBlockoutSubsystem::OnFixedUpdate(MWorld& World, float)
{
    // What came since the last frame must be solid before the physics takes its step
    if (!World.TakeChanges(Changes).IsEmpty())
    {
        Refresh(World);
        ShowFinished();
    }
}

void SBlockoutSubsystem::OnUpdate(MWorld& World, float)
{
    if (!World.TakeChanges(Changes).IsEmpty())
    {
        Refresh(World);
    }
    ShowFinished();
}

void SBlockoutSubsystem::OnEditUpdate(MWorld& World, float)
{
    Refresh(World);
    ShowFinished();
}

bool SBlockoutSubsystem::IsLoading() const
{
    return Meshes.ContainsByPredicate([](const FMade& Made)
    {
        return Made.Next.Meshes.IsValid() || (Made.Shown.Meshes.IsValid() && Made.Shown.Meshes->IsBuilding());
    });
}

void SBlockoutSubsystem::Refresh(MWorld& World)
{
    TArray<FEntity> Entities;
    World.Each<CBlockoutMeshComponent>([&Entities](FEntity Entity, const CBlockoutMeshComponent&)
    {
        if (Entity.IsActive() && Entity.HasComponent<CTransformComponent>())
        {
            Entities.Add(Entity);
        }
    });
    for (int32 Index = Meshes.Num() - 1; Index >= 0; --Index)
    {
        const FEntity Entity = Meshes[Index].Entity;
        if (Entities.Contains(Entity))
        {
            continue;
        }
        if (Entity.IsValid())
        {
            LGeneratedChildrenLibrary::DestroyAll(Entity);
        }
        Meshes.RemoveAt(Index);
    }
    for (const FEntity Entity : Entities)
    {
        FMade* Made = Meshes.FindByPredicate([Entity](const FMade& Each)
        {
            return Each.Entity == Entity;
        });
        const CBlockoutMeshComponent& Values = Entity.GetComponent<CBlockoutMeshComponent>();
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

void SBlockoutSubsystem::SetPieces(FMade& Made) const
{
    if (Loader == nullptr)
    {
        return;
    }
    const TArray<FAssetId> Materials = LBlockoutMeshesLibrary::GetMaterials(Made.Values.Solid);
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
        Piece.Key = LBlockoutMeshesLibrary::GetKey(Made.Values.Solid, Material);
        Pieces.Add(Piece);
    }
    const TSharedPtr<const FBlockoutSolid> Shared = MakeShared<const FBlockoutSolid>(Made.Values.Solid);
    const FPieces& Changed = bSameMaterials ? Made.Shown : Made.Next;
    Changed.Meshes->SetPieces(Pieces, [Shared, Materials](int32 Piece)
    {
        return LBlockoutMeshesLibrary::Build(*Shared, Materials[Piece]);
    });

    // What needs no new mesh, such as the friction, changes at once
    ShowAll(Made);
}

void SBlockoutSubsystem::ShowFinished(bool bWait)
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

void SBlockoutSubsystem::ShowNext(FMade& Made)
{
    // The old meshes stay until the children show the new ones
    const FPieces Old = MoveTemp(Made.Shown);
    Made.Shown = MoveTemp(Made.Next);
    Made.Next = FPieces();
    for (const FEntity Child : LGeneratedChildrenLibrary::Gather(Made.Entity))
    {
        if (Child.GetComponent<CGeneratedComponent>().Key >= static_cast<uint64>(Made.Shown.Meshes->Num()))
        {
            Child.Destroy();
        }
    }
    ShowAll(Made);
}

void SBlockoutSubsystem::ShowAll(const FMade& Made)
{
    for (int32 Piece = 0; Piece < Made.Shown.Materials.Num(); ++Piece)
    {
        ShowPiece(Made, Piece);
    }
}

bool SBlockoutSubsystem::Collides(const FMade& Made)
{
    // An edited world has no bodies on it
    return Made.Values.bCollides && Made.Entity.GetWorld()->GetType() != EWorldType::Edit;
}

void SBlockoutSubsystem::ShowPiece(const FMade& Made, int32 Piece)
{
    const FEntity Child = LGeneratedChildrenLibrary::FindOrMake(
        Made.Entity, static_cast<uint64>(Piece), FString::Format("{} Mesh {}", Made.Entity.GetName(), Piece));
    const CBlockoutMeshComponent& Values = Made.Values;
    const FAssetId Mesh = Made.Shown.Meshes->GetMesh(Piece);
    const FAssetId Own = Made.Shown.Materials[Piece];
    if (!Child.HasComponent<CStaticMeshComponent>())
    {
        Child.AddComponent<CStaticMeshComponent>();
    }
    Child.SetIfChanged(&CStaticMeshComponent::Mesh, Mesh);
    Child.SetIfChanged(&CStaticMeshComponent::Material, Own.IsValid() ? Own : Values.Material);
    Child.SetIfChanged(&CStaticMeshComponent::bCastShadows, Values.bCastShadows);
    if (!Collides(Made))
    {
        if (Child.HasComponent<CCollider3DComponent>())
        {
            Child.RemoveComponent<CCollider3DComponent>();
        }
        return;
    }
    CCollider3DComponent Wanted;
    Wanted.Shape = ECollider3DShape::Mesh;
    Wanted.Mesh = Mesh;
    Wanted.Friction = Values.Friction;
    const CCollider3DComponent* const Had = Child.FindComponent<CCollider3DComponent>();
    if (Had == nullptr)
    {
        Child.AddComponent(Wanted);
    }
    else if (*Had != Wanted)
    {
        Child.EditComponent<CCollider3DComponent>() = Wanted;
    }
}
