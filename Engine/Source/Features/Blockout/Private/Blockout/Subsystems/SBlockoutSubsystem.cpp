#include "Blockout/Subsystems/SBlockoutSubsystem.h"

#include "Assets/Objects/MAssetLoader.h"
#include "Blockout/Components/CBlockoutMeshComponent.h"
#include "Blockout/Libraries/LBlockoutMeshesLibrary.h"
#include "Core/Jobs/Objects/MJobSystem.h"
#include "Physics3D/Components/CCollider3DComponent.h"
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
    (void)Refresh(World);
    ShowFinished(true);
}

void SBlockoutSubsystem::OnFixedUpdate(MWorld& World, float)
{
    // What came since the last frame must be solid before the physics takes its step
    if (Refresh(World))
    {
        ShowFinished();
    }
}

void SBlockoutSubsystem::OnUpdate(MWorld& World, float)
{
    (void)Refresh(World);
    ShowFinished();
}

void SBlockoutSubsystem::OnEditUpdate(MWorld& World, float DeltaTime)
{
    OnUpdate(World, DeltaTime);
}

bool SBlockoutSubsystem::IsLoading() const
{
    return Meshes.GetRecords().ContainsByPredicate([](const TUniquePtr<FMade>& Made)
    {
        return Made->Pieces.IsValid() && Made->Pieces->IsBuilding();
    });
}

bool SBlockoutSubsystem::Refresh(MWorld& World)
{
    const auto Leave = [](const FMade& Made)
    {
        if (Made.Entity.IsValid())
        {
            LGeneratedChildrenLibrary::DestroyAll(Made.Entity);
        }
    };
    return Meshes.Follow(World, Leave, [this](FMade& Made) { SetPieces(Made); });
}

void SBlockoutSubsystem::SetPieces(FMade& Made) const
{
    if (Loader == nullptr)
    {
        return;
    }
    if (!Made.Pieces.IsValid())
    {
        Made.Pieces = MakeUnique<MPieceChildren>(Jobs, *Loader, Made.Entity, "Mesh");
    }
    Made.Values = Made.Entity.GetComponent<CBlockoutMeshComponent>();
    const TArray<FAssetId> Materials = LBlockoutMeshesLibrary::GetMaterials(Made.Values.Solid);
    uint64 Layout = static_cast<uint64>(Materials.Num());
    TArray<FMeshPiece> Pieces;
    for (const FAssetId Material : Materials)
    {
        // A piece never changes its material, as its last mesh has the faces of the old one until the new mesh is built
        Layout = HashCombine(Layout, Material.GetTypeHash());
        FMeshPiece& Piece = Pieces.Emplace();
        Piece.Key = LBlockoutMeshesLibrary::GetKey(Made.Values.Solid, Material);
        Piece.Material = Material.IsValid() ? Material : Made.Values.Material;
    }
    const TSharedPtr<const FBlockoutSolid> Shared = MakeShared<const FBlockoutSolid>(Made.Values.Solid);
    Made.Pieces->Choose(Layout).SetPieces(Pieces, [Shared, Materials](int32 Piece)
    {
        return LBlockoutMeshesLibrary::Build(*Shared, Materials[Piece]);
    });

    // What needs no new mesh, such as the friction, changes at once
    Made.Pieces->ShowAll([&Made](FEntity Child, int32) { ShowPiece(Made, Child); });
}

void SBlockoutSubsystem::ShowFinished(bool bWait)
{
    for (const TUniquePtr<FMade>& Each : Meshes.GetRecords())
    {
        const FMade& Made = *Each;
        if (!Made.Entity.IsValid() || !Made.Pieces.IsValid())
        {
            continue;
        }

        // A floor must be there before anything falls through it; later changes come as they are built
        if (bWait || (!Made.Pieces->IsShown() && Collides(Made)))
        {
            Made.Pieces->Finish();
        }
        Made.Pieces->Update([&Made](FEntity Child, int32) { ShowPiece(Made, Child); });
    }
}

bool SBlockoutSubsystem::Collides(const FMade& Made)
{
    // An edited world has no bodies on it
    return Made.Values.bCollides && Made.Entity.GetWorld()->GetType() != EWorldType::Edit;
}

void SBlockoutSubsystem::ShowPiece(const FMade& Made, FEntity Child)
{
    const CBlockoutMeshComponent& Values = Made.Values;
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
    Wanted.Mesh = Child.GetComponent<CStaticMeshComponent>().Mesh;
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
