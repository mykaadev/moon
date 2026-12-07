#include "Physics3D/MPhysics3D.h"

#include "Jobs/MJobSystem.h"
#include "Profiling/Library/FTrace.h"

#include "Assets/MAssetLoader.h"
#include "Components/Data/Components.h"
#include "Meshes/Library/FMeshes.h"
#include "Physics3D/Library/FBox3D.h"

#include <box3d/box3d.h>

/** How far, as a share of its radius, a point of a ball or capsule piece may lie from the fitted shape before the piece is a hull instead */
static constexpr float RoundTolerance = 0.1f;

void MPhysics3D::PrepareCollisions(TArrayView<const MEntity> Entities)
{
    const TArray<FWantedCollision> Wanted = FindWantedCollisions(Entities);
    if (Wanted.IsEmpty())
    {
        return;
    }
    ENGINE_TRACE_SCOPE("Physics3D.Cook");
    if (Loader == nullptr)
    {
        for (const FWantedCollision& Each : Wanted)
        {
            const FMeshKey Key = Each.Collision->Key;
            ReportAsset(Key, Each.Entity, "The physics has no asset loader.");
            Collisions.Remove(Key);
        }
        return;
    }
    const TArray<FAssetCollision*> Loaded = LoadCollisionMeshes(Wanted);
    BuildCollisions(Loaded);
}

TArray<MPhysics3D::FWantedCollision> MPhysics3D::FindWantedCollisions(TArrayView<const MEntity> Entities)
{
    // What each mesh is asked for, when its art gives no pieces: the triangles or one hull; a mesh made already,
    // with what is asked for, is left out, so a moving body costs nothing here
    TArray<FWantedCollision> Wanted;
    for (const MEntity Entity : Entities)
    {
        const FCollider3DComponent* const Collider = WantsBody(Entity) ? Entity.Find<FCollider3DComponent>() : nullptr;
        if (Collider == nullptr || Collider->Shape != ECollider3DShape::Mesh)
        {
            continue;
        }
        const FMeshKey Key = GetMeshKey(Entity, *Collider);
        if (!Key.Id.IsValid())
        {
            continue;
        }
        const FBody3DComponent* const Settings = Entity.Find<FBody3DComponent>();
        const TOptional<FBody3DComponent> Body = Settings != nullptr ? TOptional<FBody3DComponent>(*Settings) : TOptional<FBody3DComponent>();
        FAssetCollision& Collision = Collisions.FindOrAdd(Key);
        Collision.Key = Key;
        Collision.Wanted |= FBox3D::UsesTriangles(FBox3D::GetType(Body, *Collider), Collider->bSensor) ? FAssetCollision::TrianglesPart : FAssetCollision::HullPart;
        const bool bListed = Wanted.ContainsByPredicate([&Collision](const FWantedCollision& Each)
        {
            return Each.Collision == &Collision;
        });
        if ((Collision.Mesh.IsValid() && !NeedsBuild(Collision)) || bListed)
        {
            continue;
        }
        Wanted.Add({&Collision, Entity});
    }
    return Wanted;
}

TArray<MPhysics3D::FAssetCollision*> MPhysics3D::LoadCollisionMeshes(TArrayView<const FWantedCollision> Wanted)
{
    // Asked for all at once, then waited for one by one; while a reload runs, a mesh is the copy read before
    for (const FWantedCollision& Each : Wanted)
    {
        if (!Each.Collision->Mesh.IsValid())
        {
            Loader->RequestMeshData(Each.Collision->Key.Id);
        }
    }
    TArray<FAssetCollision*> Loaded;
    for (const FWantedCollision& Each : Wanted)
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
                ReportAsset(Key, Each.Entity, Read.GetError().Message);
                Collisions.Remove(Key);
                continue;
            }
            Collision.Mesh = Read.GetValue();
        }
        Loaded.Add(&Collision);
    }
    return Loaded;
}

void MPhysics3D::BuildCollisions(TArrayView<FAssetCollision* const> Built)
{
    // Each collision on its own worker: a big mesh's hull or triangles take the longest, and the others go on beside it
    const auto Build = [Built](int32 Begin, int32 End, int32)
    {
        for (int32 Index = Begin; Index < End; ++Index)
        {
            BuildCollision(*Built[Index]);
        }
    };
    if (Jobs != nullptr)
    {
        Jobs->ParallelFor(Built.Num(), 1, Build);
    }
    else
    {
        Build(0, Built.Num(), 0);
    }
}

void MPhysics3D::BuildCollision(FAssetCollision& Collision)
{
    const uint8 Lacking = Collision.Wanted & ~Collision.Built;
    Collision.Built |= Collision.Wanted;
    const FMeshData& Mesh = *Collision.Mesh;

    // A part the mesh does not have has no sections and no pieces, so it gives nothing
    if (Collision.Key.Part != 0)
    {
        const int32 Part = Mesh.Parts.IndexOfByPredicate([&Mesh, &Collision](const FMeshPart& Each)
        {
            return Mesh.Nodes.IsValidIndex(Each.Node) && FMeshes::GetPartKey(Mesh.Nodes[Each.Node].Name) == Collision.Key.Part;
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
        const TArray<FVector> Points = FMeshes::GetFullMeshPoints(Mesh, Collision.Part);
        Collision.Hull = FBox3D::MakeHull(Points);
    }
    if ((Lacking & FAssetCollision::TrianglesPart) != 0)
    {
        Collision.Triangles = FBox3D::MakeTriangles(Mesh, Collision.Part);
    }
}

void MPhysics3D::ReloadCollisions()
{
    if (Loader == nullptr || Loader->GetMeshReadCount() == SeenMeshReads)
    {
        return;
    }
    SeenMeshReads = Loader->GetMeshReadCount();

    // A mesh the loader has a new copy of is made again, asked for what the old one was
    TArray<FAssetCollision> Old;
    TArray<FAssetCollision*> Reloaded;
    for (auto& [Key, Collision] : Collisions)
    {
        const TSharedPtr<const FMeshData> Mesh = Loader->FindMeshData(Key.Id);
        if (!Mesh.IsValid() || Mesh == Collision.Mesh)
        {
            continue;
        }
        FAssetCollision Fresh;
        Fresh.Key = Key;
        Fresh.Mesh = Mesh;
        Fresh.Wanted = Collision.Wanted;
        Old.Add(MoveTemp(Collision));
        Collision = MoveTemp(Fresh);
        FailedAssets.Remove(Key);
        Reloaded.Add(&Collision);
    }
    if (Reloaded.IsEmpty())
    {
        return;
    }
    ENGINE_TRACE_SCOPE("Physics3D.Cook");
    BuildCollisions(Reloaded);

    // The old collision lives until the bodies that use it have new shapes: triangle shapes point into it
    for (FBody& Body : Bodies)
    {
        const bool bReloaded = Old.ContainsByPredicate([&Body](const FAssetCollision& Each)
        {
            return Each.Key == Body.MeshKey;
        });
        if (bReloaded && Body.Collider.IsSet() && Body.Collider->Shape == ECollider3DShape::Mesh)
        {
            RemakeShapes(Body);
        }
    }
}

void MPhysics3D::MakePieces(FAssetCollision& Collision)
{
    // A part's pieces lie in the part's own space, as its triangles do
    const FMeshData& Mesh = *Collision.Mesh;
    const bool bPart = Mesh.Parts.IsValidIndex(Collision.Part);
    const FTransform Space = bPart ? FMeshes::GetNodeTransform(Mesh, Mesh.Parts[Collision.Part].Node) : FTransform();
    for (const FMeshCollision& Source : Mesh.Collision)
    {
        if (Source.Points.IsEmpty() || Source.Part != Collision.Part)
        {
            continue;
        }
        const FTransform Node = FMeshes::GetNodeTransform(Mesh, Source.Node).GetRelativeTo(Space);
        const FString Name = Mesh.Nodes.IsValidIndex(Source.Node) ? Mesh.Nodes[Source.Node].Name : FString("its own");
        const bool bRoundShape = Source.Shape == EMeshCollisionShape::Sphere || Source.Shape == EMeshCollisionShape::Capsule;
        FCollisionPiece Piece;
        if (bRoundShape && FitRoundPiece(Source, Node, Piece))
        {
            Collision.Pieces.Add(Piece);
            continue;
        }
        if (bRoundShape)
        {
            FLog::Warning(LogPhysics3D, "The collision piece of the node '{}' of the mesh '{}' is not round enough to be a {}; it collides as its convex hull.", Name, Collision.Key.Id.ToString(), Source.Shape == EMeshCollisionShape::Sphere ? "ball" : "capsule");
        }

        // A box or a hull, in the body's or part's space: a box's hull is exact at any turn
        TArray<FVector> Placed;
        for (const FVector& Point : Source.Points)
        {
            Placed.Add(Node.TransformPosition(Point));
        }
        Piece.Hull = FBox3D::MakeHull(Placed);
        if (Piece.Hull == nullptr)
        {
            FLog::Warning(LogPhysics3D, "The collision piece of the node '{}' of the mesh '{}' is flat; it is left out.", Name, Collision.Key.Id.ToString());
            continue;
        }
        Collision.Pieces.Add(Piece);
    }
}

bool MPhysics3D::FitRoundPiece(const FMeshCollision& Source, const FTransform& Node, FCollisionPiece& OutPiece)
{
    // Fitted in its node's space, along the longest side of the box around its points; a capsule whose points stray from
    // the fitted one, such as a box named a capsule, is its hull instead
    FVector Min = Source.Points[0];
    FVector Max = Source.Points[0];
    for (const FVector& Point : Source.Points)
    {
        Min = FVector::Min(Min, Point);
        Max = FVector::Max(Max, Point);
    }
    const FVector Center = (Min + Max) * 0.5f;
    const FVector Half = (Max - Min) * 0.5f;
    FVector Axis{};
    float Radius = (Half.X + Half.Y + Half.Z) / 3.0f;
    float Reach = 0.0f;
    if (Source.Shape == EMeshCollisionShape::Capsule)
    {
        const float Long = FMath::Max(FMath::Max(Half.X, Half.Y), Half.Z);
        Axis = Long == Half.X ? FVector::Forward() : (Long == Half.Y ? FVector::Right() : FVector::Up());
        Radius = (Half.X + Half.Y + Half.Z - Long) * 0.5f;
        Reach = FMath::Max(Long - Radius, 0.0f);
    }
    const FVector Start = Center - Axis * Reach;
    const FVector End = Center + Axis * Reach;
    bool bRound = Radius > 0.0f;
    for (const FVector& Point : Source.Points)
    {
        const float Along = Reach > 0.0f ? FMath::Clamp(FVector::DotProduct(Point - Start, Axis) / (2.0f * Reach), 0.0f, 1.0f) : 0.0f;
        const float Distance = (Point - (Start + Axis * (2.0f * Reach * Along))).Length();
        bRound = bRound && FMath::Abs(Distance - Radius) <= Radius * RoundTolerance;
    }
    if (!bRound)
    {
        return false;
    }
    OutPiece.Start = Node.TransformPosition(Start);
    OutPiece.End = Reach > 0.0f ? Node.TransformPosition(End) : OutPiece.Start;
    OutPiece.Radius = Radius * FMath::Min(FMath::Min(FMath::Abs(Node.Scale.X), FMath::Abs(Node.Scale.Y)), FMath::Abs(Node.Scale.Z));
    return true;
}

MPhysics3D::FMeshKey MPhysics3D::GetMeshKey(MEntity Entity, const FCollider3DComponent& Collider)
{
    // The part the entity draws moves with the entity, so its collision does too
    const FStaticMeshComponent* const Mesh = Entity.Find<FStaticMeshComponent>();
    const FAssetId Id = Collider.Mesh.IsValid() ? Collider.Mesh : (Mesh != nullptr ? Mesh->Mesh : FAssetId{});
    const bool bPart = Mesh != nullptr && Mesh->Mesh == Id && !Mesh->Part.IsEmpty();
    return {.Id = Id, .Part = bPart ? FMeshes::GetPartKey(Mesh->Part) : 0};
}

void MPhysics3D::ReportAsset(FMeshKey Key, MEntity Entity, FStringView Why)
{
    if (FailedAssets.Contains(Key))
    {
        return;
    }
    FailedAssets.Add(Key);
    FLog::Error(LogPhysics3D, "The collider of '{}' cannot use the asset '{}'. {}", Entity.GetName(), Key.Id.ToString(), Why);
}

const FGrayImage* MPhysics3D::FindHeightMap(FAssetId Id, MEntity Entity)
{
    if (Loader == nullptr)
    {
        ReportAsset({.Id = Id}, Entity, "The physics has no asset loader.");
        return nullptr;
    }
    const TResult<TSharedPtr<const FGrayImage>> Loaded = Loader->LoadHeightMap(Id);
    if (Loaded.IsError())
    {
        ReportAsset({.Id = Id}, Entity, Loaded.GetError().Message);
        return nullptr;
    }

    // Holding the heights keeps them loaded; a reloaded image is a new copy, whose problems are reported anew
    TSharedPtr<const FGrayImage>& Held = HeightMaps.FindOrAdd(Id);
    if (Held != Loaded.GetValue())
    {
        Held = Loaded.GetValue();
        FailedAssets.Remove({.Id = Id});
    }
    return Held.Get();
}

void MPhysics3D::ReleaseHeightMaps()
{
    if (!bHeightFieldsDestroyed)
    {
        return;
    }
    bHeightFieldsDestroyed = false;
    TSet<FAssetId> Used;
    for (const FBody& Body : Bodies)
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

MPhysics3D::FAssetCollision::FAssetCollision(FAssetCollision&& Other) noexcept
    : Key(Other.Key), Part(Other.Part), Mesh(MoveTemp(Other.Mesh)), Pieces(MoveTemp(Other.Pieces)), Hull(Other.Hull), Triangles(Other.Triangles), Wanted(Other.Wanted), Built(Other.Built)
{
    Other.Pieces.Clear();
    Other.Hull = nullptr;
    Other.Triangles = nullptr;
}

MPhysics3D::FAssetCollision& MPhysics3D::FAssetCollision::operator=(FAssetCollision&& Other) noexcept
{
    // What this held goes with Taken
    FAssetCollision Taken(MoveTemp(Other));
    Swap(Key, Taken.Key);
    Swap(Part, Taken.Part);
    Swap(Mesh, Taken.Mesh);
    Swap(Pieces, Taken.Pieces);
    Swap(Hull, Taken.Hull);
    Swap(Triangles, Taken.Triangles);
    Swap(Wanted, Taken.Wanted);
    Swap(Built, Taken.Built);
    return *this;
}

MPhysics3D::FAssetCollision::~FAssetCollision()
{
    for (const FCollisionPiece& Piece : Pieces)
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
