#include "Physics3D/Subsystems/SPhysics3DSubsystemCollisions.h"

#include "Core/Jobs/Objects/MJobSystem.h"
#include "Core/Profiling/Libraries/LTraceLibrary.h"
#include "Physics3D/Components/CBody3DComponent.h"
#include "Physics3D/Components/CCollider3DComponent.h"
#include "World/Components/CStaticMeshComponent.h"

#include "Assets/Meshes/Libraries/LMeshesLibrary.h"
#include "Assets/Objects/MAssetLoader.h"
#include "Physics3D/Libraries/LBox3DLibrary.h"

#include <box3d/box3d.h>

/** How far, as a share of its radius, a point may lie from a fitted round shape */
static constexpr float RoundTolerance = 0.1f;

SPhysics3DSubsystem::MCollisions::MCollisions(MJobSystem* InJobs, MAssetLoader* InLoader)
    : Jobs(InJobs),
      Loader(InLoader)
{
}

void SPhysics3DSubsystem::MCollisions::Prepare(TArrayView<const FEntity> Entities)
{
    const TArray<FWanted> Wanted = FindWanted(Entities);
    if (Wanted.IsEmpty())
    {
        return;
    }
    ENGINE_TRACE_SCOPE("Physics3D.Cook");
    if (Loader == nullptr)
    {
        for (const FWanted& Each : Wanted)
        {
            const FMeshKey Key = Each.Collision->Key;
            Report(Key, Each.Entity, "The physics has no asset loader.");
            Collisions.Remove(Key);
        }
        return;
    }
    const TArray<FAssetCollision*> Loaded = LoadMeshes(Wanted);
    BuildAll(Loaded);
}

TArray<SPhysics3DSubsystem::MCollisions::FWanted> SPhysics3DSubsystem::MCollisions::FindWanted(TArrayView<const FEntity> Entities)
{
    // What each mesh without art pieces is asked for: triangles or one hull
    TArray<FWanted> Wanted;
    for (const FEntity Entity : Entities)
    {
        const CCollider3DComponent* const Collider = WantsBody(Entity) ? Entity.FindComponent<CCollider3DComponent>() : nullptr;
        if (Collider == nullptr || Collider->Shape != ECollider3DShape::Mesh)
        {
            continue;
        }
        const FMeshKey Key = GetMeshKey(Entity, *Collider);
        if (!Key.Id.IsValid())
        {
            continue;
        }
        const CBody3DComponent* const Settings = Entity.FindComponent<CBody3DComponent>();
        const TOptional<CBody3DComponent> Body =
            Settings != nullptr ? TOptional<CBody3DComponent>(*Settings) : TOptional<CBody3DComponent>();
        TUniquePtr<FAssetCollision>& Made = Collisions.FindOrAdd(Key);
        if (!Made.IsValid())
        {
            Made = MakeUnique<FAssetCollision>();
        }
        FAssetCollision& Collision = *Made;
        Collision.Key = Key;
        Collision.Wanted |= LBox3DLibrary::UsesTriangles(LBox3DLibrary::GetType(Body, *Collider), Collider->bSensor)
            ? FAssetCollision::TrianglesPart
            : FAssetCollision::HullPart;
        const bool bListed = Wanted.ContainsByPredicate([&Collision](const FWanted& Each)
        {
            return Each.Collision == &Collision;
        });
        if ((Collision.Mesh.IsValid() && !Collision.NeedsBuild()) || bListed)
        {
            continue;
        }
        Wanted.Add(FWanted(&Collision, Entity));
    }
    return Wanted;
}

TArray<SPhysics3DSubsystem::MCollisions::FAssetCollision*> SPhysics3DSubsystem::MCollisions::LoadMeshes(TArrayView<const FWanted> Wanted)
{
    // Asked for all at once, then waited for one by one
    for (const FWanted& Each : Wanted)
    {
        if (!Each.Collision->Mesh.IsValid())
        {
            Loader->RequestMeshData(Each.Collision->Key.Id);
        }
    }
    TArray<FAssetCollision*> Loaded;
    for (const FWanted& Each : Wanted)
    {
        FAssetCollision& Collision = *Each.Collision;
        if (!Collision.Mesh.IsValid())
        {
            Collision.Mesh = Loader->FindMeshData(Collision.Key.Id);
        }
        if (!Collision.Mesh.IsValid())
        {
            const TResult<TSharedPtr<const FMeshData>> Read = Loader->LoadMeshData(Collision.Key.Id);
            if (Read.IsError())
            {
                const FMeshKey Key = Collision.Key;
                Report(Key, Each.Entity, Read.GetError().Message);
                Collisions.Remove(Key);
                continue;
            }
            Collision.Mesh = Read.GetValue();
        }
        Loaded.Add(&Collision);
    }
    return Loaded;
}

void SPhysics3DSubsystem::MCollisions::BuildAll(TArrayView<FAssetCollision* const> Built)
{
    // Each collision on its own worker, so the others go on beside the longest
    const auto BuildRange = [Built](int32 Begin, int32 End, int32)
    {
        for (int32 Index = Begin; Index < End; ++Index)
        {
            Build(*Built[Index]);
        }
    };
    if (Jobs != nullptr)
    {
        Jobs->ParallelFor(Built.Num(), 1, BuildRange);
    }
    else
    {
        BuildRange(0, Built.Num(), 0);
    }
}

void SPhysics3DSubsystem::MCollisions::Build(FAssetCollision& Collision)
{
    const uint8 Lacking = Collision.Wanted & ~Collision.Built;
    Collision.Built |= Collision.Wanted;
    const FMeshData& Mesh = *Collision.Mesh;

    // A part the mesh does not have has no sections and no pieces, so it gives nothing
    if (Collision.Key.Part != 0)
    {
        const int32 Part = Mesh.Parts.IndexOfByPredicate([&Mesh, &Collision](const FMeshPart& Each)
        {
            return Mesh.Nodes.IsValidIndex(Each.Node)
                && LMeshesLibrary::GetPartKey(Mesh.Nodes[Each.Node].Name) == Collision.Key.Part;
        });
        Collision.Part = Part != IndexNone ? Part : FAssetCollision::MissingPart;
    }
    if ((Lacking & FAssetCollision::PiecesPart) != 0)
    {
        MakePieces(Collision);
    }

    // With the art's pieces, the hull and the triangles are never needed
    if (!Collision.Pieces.IsEmpty())
    {
        Collision.Built = FAssetCollision::PiecesPart | FAssetCollision::HullPart | FAssetCollision::TrianglesPart;
        return;
    }
    if ((Lacking & FAssetCollision::HullPart) != 0)
    {
        const TArray<FVector> Points = LMeshesLibrary::GetFullMeshPoints(Mesh, Collision.Part);
        Collision.Hull = LBox3DLibrary::MakeHull(Points);
    }
    if ((Lacking & FAssetCollision::TrianglesPart) != 0)
    {
        Collision.Triangles = LBox3DLibrary::MakeTriangles(Mesh, Collision.Part);
    }
}

TArray<TUniquePtr<SPhysics3DSubsystem::MCollisions::FAssetCollision>> SPhysics3DSubsystem::MCollisions::Reload()
{
    TArray<TUniquePtr<FAssetCollision>> Old;
    if (Loader == nullptr || Loader->GetMeshReadCount() == SeenMeshReads)
    {
        return Old;
    }
    SeenMeshReads = Loader->GetMeshReadCount();

    // A mesh the loader has a new copy of is made again, asked for what the old one was
    TArray<FAssetCollision*> Reloaded;
    for (auto& [Key, Collision] : Collisions)
    {
        const TSharedPtr<const FMeshData> Mesh = Loader->FindMeshData(Key.Id);
        if (!Mesh.IsValid() || Mesh == Collision->Mesh)
        {
            continue;
        }
        TUniquePtr<FAssetCollision> Fresh = MakeUnique<FAssetCollision>();
        Fresh->Key = Key;
        Fresh->Mesh = Mesh;
        Fresh->Wanted = Collision->Wanted;
        Old.Add(MoveTemp(Collision));
        Collision = MoveTemp(Fresh);
        FailedAssets.Remove(Key);
        Reloaded.Add(Collision.Get());
    }
    if (!Reloaded.IsEmpty())
    {
        ENGINE_TRACE_SCOPE("Physics3D.Cook");
        BuildAll(Reloaded);
    }
    return Old;
}

SPhysics3DSubsystem::MCollisions::FAssetCollision* SPhysics3DSubsystem::MCollisions::Find(const FMeshKey& Key)
{
    TUniquePtr<FAssetCollision>* const Found = Collisions.Find(Key);
    return Found != nullptr ? Found->Get() : nullptr;
}

void SPhysics3DSubsystem::MCollisions::MakePieces(FAssetCollision& Collision)
{
    // A part's pieces lie in the part's own space, as its triangles do
    const FMeshData& Mesh = *Collision.Mesh;
    const bool bPart = Mesh.Parts.IsValidIndex(Collision.Part);
    const FTransform Space = bPart ? LMeshesLibrary::GetNodeTransform(Mesh, Mesh.Parts[Collision.Part].Node) : FTransform();
    for (const FMeshCollision& Source : Mesh.Collision)
    {
        if (Source.Points.IsEmpty() || Source.Part != Collision.Part)
        {
            continue;
        }
        const FTransform Node = LMeshesLibrary::GetNodeTransform(Mesh, Source.Node).GetRelativeTo(Space);
        const FString Name = Mesh.Nodes.IsValidIndex(Source.Node) ? Mesh.Nodes[Source.Node].Name : FString("its own");
        const bool bRoundShape =
            Source.Shape == EMeshCollisionShape::Sphere || Source.Shape == EMeshCollisionShape::Capsule;
        FPiece Piece;
        if (bRoundShape && FitRoundPiece(Source, Node, Piece))
        {
            Collision.Pieces.Add(Piece);
            continue;
        }
        if (bRoundShape)
        {
            LLogLibrary::Warning(LogPhysics3D,
                "The collision piece of the node '{}' of the mesh '{}' is not round enough to be a {}; it collides as "
                "its convex hull.",
                Name, Collision.Key.Id.ToString(), Source.Shape == EMeshCollisionShape::Sphere ? "ball" : "capsule");
        }

        // A box or a hull, in the body's or part's space: a box's hull is exact at any turn
        TArray<FVector> Placed;
        for (const FVector& Point : Source.Points)
        {
            Placed.Add(Node.TransformPosition(Point));
        }
        Piece.Hull = LBox3DLibrary::MakeHull(Placed);
        if (Piece.Hull == nullptr)
        {
            LLogLibrary::Warning(LogPhysics3D,
                "The collision piece of the node '{}' of the mesh '{}' is flat; it is left out.", Name,
                Collision.Key.Id.ToString());
            continue;
        }
        Collision.Pieces.Add(Piece);
    }
}

bool SPhysics3DSubsystem::MCollisions::FitRoundPiece(const FMeshCollision& Source, const FTransform& Node, FPiece& OutPiece)
{
    // Fitted along the longest side of the point box
    FVector Min = Source.Points[0];
    FVector Max = Source.Points[0];
    for (const FVector& Point : Source.Points)
    {
        Min = FVector::Min(Min, Point);
        Max = FVector::Max(Max, Point);
    }
    const FVector Center = (Min + Max) * 0.5f;
    const FVector Half = (Max - Min) * 0.5f;
    FVector Axis;
    float Radius = (Half.X + Half.Y + Half.Z) / 3.0f;
    float Reach = 0.0f;
    if (Source.Shape == EMeshCollisionShape::Capsule)
    {
        const float Long = LMathLibrary::Max(LMathLibrary::Max(Half.X, Half.Y), Half.Z);
        Axis = Long == Half.X ? FVector::Forward() : (Long == Half.Y ? FVector::Right() : FVector::Up());
        Radius = (Half.X + Half.Y + Half.Z - Long) * 0.5f;
        Reach = LMathLibrary::Max(Long - Radius, 0.0f);
    }
    const FVector Start = Center - Axis * Reach;
    const FVector End = Center + Axis * Reach;
    bool bRound = Radius > 0.0f;
    for (const FVector& Point : Source.Points)
    {
        const float Along =
            Reach > 0.0f ? LMathLibrary::Clamp(FVector::DotProduct(Point - Start, Axis) / (2.0f * Reach), 0.0f, 1.0f) : 0.0f;
        const float Distance = (Point - (Start + Axis * (2.0f * Reach * Along))).Length();
        bRound = bRound && LMathLibrary::Abs(Distance - Radius) <= Radius * RoundTolerance;
    }
    if (!bRound)
    {
        return false;
    }
    OutPiece.Start = Node.TransformPosition(Start);
    OutPiece.End = Reach > 0.0f ? Node.TransformPosition(End) : OutPiece.Start;
    OutPiece.Radius =
        Radius * LMathLibrary::Min(LMathLibrary::Min(LMathLibrary::Abs(Node.Scale.X), LMathLibrary::Abs(Node.Scale.Y)), LMathLibrary::Abs(Node.Scale.Z));
    return true;
}

SPhysics3DSubsystem::FMeshKey SPhysics3DSubsystem::MCollisions::GetMeshKey(FEntity Entity, const CCollider3DComponent& Collider)
{
    // The part the entity draws moves with the entity, so its collision does too
    const CStaticMeshComponent* const Mesh = Entity.FindComponent<CStaticMeshComponent>();
    const FAssetId Id = Collider.Mesh.IsValid() ? Collider.Mesh : (Mesh != nullptr ? Mesh->Mesh : FAssetId());
    const bool bPart = Mesh != nullptr && Mesh->Mesh == Id && !Mesh->Part.IsEmpty();
    return FMeshKey(Id, bPart ? LMeshesLibrary::GetPartKey(Mesh->Part) : 0);
}

void SPhysics3DSubsystem::MCollisions::Report(FMeshKey Key, FEntity Entity, FStringView Why)
{
    if (FailedAssets.Contains(Key))
    {
        return;
    }
    FailedAssets.Add(Key);
    LLogLibrary::Error(
        LogPhysics3D, "The collider of '{}' cannot use the asset '{}'. {}", Entity.GetName(), Key.Id.ToString(), Why);
}

const FGrayImage* SPhysics3DSubsystem::MCollisions::LoadHeightMap(FAssetId Id, FEntity Entity)
{
    if (Loader == nullptr)
    {
        Report(FMeshKey(Id), Entity, "The physics has no asset loader.");
        return nullptr;
    }
    const TResult<TSharedPtr<const FGrayImage>> Loaded = Loader->LoadHeightMap(Id);
    if (Loaded.IsError())
    {
        Report(FMeshKey(Id), Entity, Loaded.GetError().Message);
        return nullptr;
    }

    // Holding the heights keeps them loaded
    TSharedPtr<const FGrayImage>& Held = HeightMaps.FindOrAdd(Id);
    if (Held != Loaded.GetValue())
    {
        Held = Loaded.GetValue();
        FailedAssets.Remove(FMeshKey(Id));
    }
    return Held.Get();
}

const FGrayImage* SPhysics3DSubsystem::MCollisions::FindHeightMap(FAssetId Id) const
{
    const TSharedPtr<const FGrayImage>* const Held = HeightMaps.Find(Id);
    return Held != nullptr ? Held->Get() : nullptr;
}

void SPhysics3DSubsystem::MCollisions::ReleaseHeightMaps(TArrayView<const FBody> Live)
{
    TSet<FAssetId> Used;
    for (const FBody& Body : Live)
    {
        if (Body.HeightField != nullptr && Body.Collider.IsSet())
        {
            Used.Add(Body.Collider->HeightMap);
        }
    }
    TArray<FAssetId> Unused;
    for (const auto& [Id, Map] : HeightMaps)
    {
        if (!Used.Contains(Id))
        {
            Unused.Add(Id);
        }
    }
    for (const FAssetId Id : Unused)
    {
        HeightMaps.Remove(Id);
    }
}

SPhysics3DSubsystem::MCollisions::FAssetCollision::~FAssetCollision()
{
    for (const FPiece& Piece : Pieces)
    {
        if (Piece.Hull != nullptr)
        {
            b3DestroyHull(Piece.Hull);
        }
    }
    if (Hull != nullptr)
    {
        b3DestroyHull(Hull);
    }
    if (Triangles != nullptr)
    {
        b3DestroyMesh(Triangles);
    }
}
