#include "Terrain/MTerrain.h"

#include "Assets/MAssetLoader.h"
#include "Assets/MAssetRegistry.h"
#include "Components/Data/Components.h"
#include "Components/Library/FCameras.h"
#include "Components/Library/FGeneratedChildren.h"
#include "Components/MComponentRegistry.h"
#include "Debug/Library/FDebugLines.h"
#include "Debug/MDebugDraw.h"
#include "Jobs/MJobSystem.h"
#include "Materials/Library/FMaterials.h"
#include "Misc/Library/FHash.h"
#include "Physics3D/Components/Physics3DComponents.h"
#include "Profiling/Library/FTrace.h"
#include "Terrain/Components/TerrainComponents.h"
#include "Terrain/Library/FAreas.h"
#include "Terrain/Library/FTerrainChunks.h"
#include "Terrain/Library/FTerrainPaints.h"
#include "Terrain/Library/FTerrainSculpts.h"
#include "Terrain/Library/FTerrainSurface.h"
#include "Terrain/Library/FTerrainVolumes.h"
#include "Terrain/MTerrainSculpts.h"
#include "World/MWorld.h"

static constexpr FLogCategory LogTerrain = FLogCategory("Terrain");

/** The spacing of the area outline points, and how far above the ground they float */
static constexpr float AreaLineSpacing = 150.0f;
static constexpr float AreaLineLift = 25.0f;

void MTerrain::RegisterSubsystem(MComponentRegistry& Types)
{
    FSubsystemType Type;
    Type.Group = ETickGroup::PrePhysics;
    Type.UsedWith = {&FReflection::GetStruct<FTerrainComponent>()};
    Type.bInEditor = true;
    Types.RegisterSubsystem<MTerrain>(MoveTemp(Type));
}

void MTerrain::Initialize(MSession& Session)
{
    Jobs = Session.FindSubsystem<MJobSystem>();
    Loader = Session.FindSubsystem<MAssetLoader>();
    Registry = Session.FindSubsystem<MAssetRegistry>();
    Sculpts = Session.FindSubsystem<MTerrainSculpts>();
    if (Sculpts == nullptr)
    {
        // A tool or a test may start only some subsystems, and its terrain has ground all the same
        OwnSculpts = MakeUnique<MTerrainSculpts>();
        OwnSculpts->Initialize(Session);
        Sculpts = OwnSculpts.Get();
    }
}

MTerrain::~MTerrain()
{
    for (FMade& Made : Terrains)
    {
        ReleaseAll(Made);
    }
}

void MTerrain::OnStart(MWorld& World)
{
    // Before the first physics step, so the ground is there from the start
    Changes = World.WatchChanges<FTerrainComponent, FAreaComponent, FTerrainModifierComponent, FTerrainVolumeComponent, FSplineComponent>();
    Refresh(World);
    FinishBuilds();
    static_cast<void>(World.TakeChanges(Changes));
}

void MTerrain::OnUpdate(MWorld& World, float)
{
    for (FMade& Made : Terrains)
    {
        SetViews(World, Made);
    }
    FinishBuilds();
    const bool bSculpted = Sculpts != nullptr && Sculpts->GetRevision() != SeenSculpts;
    if (!World.TakeChanges(Changes).IsEmpty() || bSculpted || HaveModifiersChanged())
    {
        Refresh(World);
    }
}

void MTerrain::OnEditUpdate(MWorld& World, float)
{
    Refresh(World);
    FinishBuilds();
}

bool MTerrain::HaveModifiersChanged()
{
    // Moving an entity is no change of its components, so those of the few modifiers are looked at
    bool bChanged = false;
    for (const FMade& Made : Terrains)
    {
        if (Made.Modifiers.IsValid() && !Made.Modifiers->IsEmpty() && Made.Terrain.IsValid())
        {
            bChanged = Made.Modifiers->Gather(Made.Terrain) || bChanged;
        }
    }
    return bChanged;
}

bool MTerrain::IsLoading() const
{
    return Terrains.ContainsByPredicate([](const FMade& Made)
    {
        return Made.NextChunks.IsValid() || (Made.Chunks.IsValid() && Made.Chunks->IsBuilding())
            || (Made.Collision.IsValid() && Made.Collision->IsBuilding());
    });
}

TSharedPtr<const FTerrainGround> MTerrain::FindGround(MEntity Terrain) const
{
    const FMade* const Made = FindMade(Terrain);
    return Made != nullptr ? Made->Ground : TSharedPtr<const FTerrainGround>();
}

TOptional<float> MTerrain::FindHeight(MEntity Terrain, FVector2 Point, MEntity Ignored) const
{
    const FMade* const Made = FindMade(Terrain);
    if (Made == nullptr || !Made->Ground.IsValid())
    {
        return {};
    }
    if (!Made->Ground->bModified || !Made->Modifiers.IsValid())
    {
        return FTerrainSurface::SampleHeight(*Made->Ground, Point);
    }
    const TResult<FTerrainGround> Sculpted = Sculpts->GetGround(Terrain.GetComponent<FTerrainComponent>());
    if (Sculpted.IsError())
    {
        return {};
    }
    return Made->Modifiers->SampleHeight(*Sculpted, Point, Ignored);
}

int32 MTerrain::GetBuildCount(MEntity Terrain) const
{
    const FMade* const Made = FindMade(Terrain);
    if (Made == nullptr)
    {
        return 0;
    }
    return (Made->Chunks.IsValid() ? Made->Chunks->GetBuildCount() : 0)
        + (Made->NextChunks.IsValid() ? Made->NextChunks->GetBuildCount() : 0);
}

const MTerrain::FMade* MTerrain::FindMade(MEntity Entity) const
{
    return Terrains.FindByPredicate([Entity](const FMade& Made)
    {
        return Made.Terrain == Entity;
    });
}

void MTerrain::AddDebugShapes(MWorld&, const MDebugDraw& Debug, float, TArray<FDebugShape>& Out) const
{
    if (!Debug.IsShown(FAreas::Category))
    {
        return;
    }
    for (const FMade& Made : Terrains)
    {
        if (!Made.Terrain.IsValid() || !Made.Ground.IsValid() || !Made.Terrain.HasComponent<FTerrainComponent>())
        {
            continue;
        }

        // Each outline follows the ground, a little above it so the surface does not hide it
        const FTransform Space = Made.Terrain.ComputeWorldTransform();
        for (const FAreaCapsule& Area : FAreas::GatherHoles(Made.Terrain))
        {
            const TArray<FVector2> Points = FAreas::GetOutline(Area, AreaLineSpacing);
            TArray<FVector> Outline;
            Outline.Reserve(Points.Num());
            for (const FVector2 Point : Points)
            {
                const float Height = FTerrainSurface::SampleHeight(*Made.Ground, Point) + AreaLineLift;
                Outline.Add(Space.TransformPosition(FVector(Point.X, Point.Y, Height)));
            }
            FDebugLines::AddLoop(Out, FAreas::Color, Outline, 3.0f);
        }
    }
}

void MTerrain::Refresh(MWorld& World)
{
    SeenSculpts = Sculpts != nullptr ? Sculpts->GetRevision() : 0;
    TArray<MEntity> Sources;
    World.Each<FTerrainComponent>([&Sources](MEntity Entity, const FTerrainComponent&)
    {
        if (Entity.IsActive() && Entity.HasComponent<FTransformComponent>())
        {
            Sources.Add(Entity);
        }
    });

    // A terrain that went away, or was switched off, loses its ground
    for (int32 Index = Terrains.Num() - 1; Index >= 0; --Index)
    {
        FMade& Made = Terrains[Index];
        if (Sources.Contains(Made.Terrain))
        {
            continue;
        }
        if (Made.Terrain.IsValid())
        {
            FGeneratedChildren::DestroyAll(Made.Terrain);
        }
        ReleaseAll(Made);
        Terrains.RemoveAt(Index);
    }

    // The others are made again when what their ground is made from changed
    const bool bReload = Registry != nullptr && Registry->GetChangedAssets().ContainsByPredicate([this](FAssetId Id)
    {
        const FAssetEntry* const Entry = Registry->FindAsset(Id);
        return Entry != nullptr && Entry->Type == FAssetsAssetTypes::Material;
    });
    for (const MEntity Source : Sources)
    {
        FMade* Made = Terrains.FindByPredicate([Source](const FMade& Each)
        {
            return Each.Terrain == Source;
        });
        if (Made == nullptr)
        {
            Made = &Terrains.Emplace();
            Made->Terrain = Source;
        }
        RefreshTerrain(World, *Made, bReload);
    }
}

void MTerrain::RefreshTerrain(MWorld& World, FMade& Made, bool bReload)
{
    FTerrainGround Ground;
    if (!ReadGround(Made, Ground))
    {
        return;
    }
    UpdateSurface(Made, Ground, bReload);
    const FTerrainComponent& Terrain = Made.Terrain.GetComponent<FTerrainComponent>();
    const int32 ChunkQuads = FTerrainChunks::GetChunkQuads(Terrain.ChunkQuads);
    const TArray<float> Places = {
        Ground.Size.X,
        Ground.Size.Y,
        static_cast<float>(ChunkQuads),
        static_cast<float>(Ground.Columns),
        static_cast<float>(Ground.Rows),
    };
    const uint64 Layout = FHash::Floats(1, Places) | 1;

    // The shape, then the friction, the surface and the hole areas; never 0, which means not made
    const TArray<FAreaCapsule> HoleAreas = FAreas::GatherHoles(Made.Terrain);
    TArray<float> Values = {Ground.HeightRange.X, Ground.HeightRange.Y, Terrain.Friction};
    for (const FAreaCapsule& Hole : HoleAreas)
    {
        Values.Append(TArray<float>{Hole.Start.X, Hole.Start.Y, Hole.End.X, Hole.End.Y, Hole.Radius});
    }
    const uint64 VolumeKey = Ground.Volumes.IsValid() ? Ground.Volumes->Key : 0;
    const uint64 Shape = HashCombine(HashCombine(HashCombine(Layout, Made.PixelHash), Made.SculptKey), VolumeKey);
    const uint64 Inputs = FHash::Floats(HashCombine(Shape, GetSurfaceHash(Made.Surface)), Values) | 1;
    if (Inputs == Made.Inputs)
    {
        return;
    }
    Made.Inputs = Inputs;
    Made.Problem.Clear();
    if (Terrain.Layers.Num() > FMeshMaterial::MaxLayers)
    {
        FLog::WarningOnChange(LogTerrain, Made.Problem,
            FString::Format("Terrain '{}' has {} layers; it blends only the first {}.", Made.Terrain.GetName(),
                Terrain.Layers.Num(), FMeshMaterial::MaxLayers));
    }
    else if ((Ground.Columns - 1) % ChunkQuads != 0 || (Ground.Rows - 1) % ChunkQuads != 0)
    {
        FLog::WarningOnChange(LogTerrain, Made.Problem,
            FString::Format("The {} by {} squares of terrain '{}' do not divide into chunks of {}, so the last chunks "
                            "repeat its last row and column.",
                Ground.Columns - 1, Ground.Rows - 1, Made.Terrain.GetName(), ChunkQuads));
    }
    if (Layout != Made.Layout)
    {
        Made.Layout = Layout;
        Made.ChunkQuads = ChunkQuads;
        Made.Across = FTerrainChunks::GetChunkCount(Ground.Columns, ChunkQuads);
        Made.Down = FTerrainChunks::GetChunkCount(Ground.Rows, ChunkQuads);
        Made.HolesKey = 0;
        Made.NextChunks = MakeUnique<MMeshPartition>(Jobs, *Loader);
        Made.Collision.Reset();
    }
    CutHoles(Made, Ground, HoleAreas);
    Made.Ground = MakeShared<const FTerrainGround>(MoveTemp(Ground));
    SetChunks(Made);
    SetViews(World, Made);
    SetCollision(World, Made);
    ENGINE_TRACE_COUNTER("Terrain.Chunks", Made.Across * Made.Down);
}

bool MTerrain::ReadGround(FMade& Made, FTerrainGround& Ground)
{
    const FTerrainComponent& Terrain = Made.Terrain.GetComponent<FTerrainComponent>();
    if (Sculpts != nullptr && Made.Sculpt != Terrain.Sculpt)
    {
        Sculpts->Acquire(Terrain.Sculpt);
        Sculpts->Release(Made.Sculpt);
        Made.Sculpt = Terrain.Sculpt;
    }
    TResult<FTerrainGround> Read = Sculpts != nullptr && Loader != nullptr
        ? Sculpts->GetGround(Terrain)
        : TResult<FTerrainGround>(MakeError("The session has no assets."));
    if (Read.IsError())
    {
        FLog::WarningOnChange(LogTerrain, Made.Problem,
            FString::Format("Terrain '{}' has no ground: {}", Made.Terrain.GetName(), Read.GetError().Message));
        return false;
    }
    Ground = Read.StealValue();
    if (!Made.Modifiers.IsValid())
    {
        Made.Modifiers = MakeUnique<MTerrainModifiers>();
    }
    (void)Made.Modifiers->Gather(Made.Terrain);
    Made.Modifiers->AddVolumes(Ground, Terrain.CaveDetail, FMath::Min(Terrain.Layers.Num(), FMeshMaterial::MaxLayers));
    Made.Modifiers->Apply(Ground, Jobs, *Loader);
    Ground.bModified = !Made.Modifiers->IsEmpty();
    if (Ground.Heights != Made.Hashed)
    {
        Made.Hashed = Ground.Heights;
        Made.PixelHash = Ground.Heights.IsValid() ? Ground.Heights->GetPixelHash(0) : 0;
    }
    if (Ground.Sculpt != Made.Keyed)
    {
        Made.Keyed = Ground.Sculpt;
        Made.SculptKey = Ground.Sculpt.IsValid() && FTerrainSculpts::HasMoved(*Ground.Sculpt)
            ? FTerrainSculpts::GetShapeKey(*Ground.Sculpt)
            : 0;
        Made.PaintKey = Ground.Sculpt.IsValid() ? FTerrainPaints::GetKey(*Ground.Sculpt) : 0;
    }
    return true;
}

void MTerrain::UpdateSurface(FMade& Made, const FTerrainGround& Ground, bool bReload) const
{
    const FTerrainComponent& Terrain = Made.Terrain.GetComponent<FTerrainComponent>();
    const bool bLayered = !Terrain.Layers.IsEmpty();
    FMeshMaterial& Surface = Made.Surface;
    if (!Terrain.Material.IsValid() || Registry == nullptr)
    {
        // With layers, their images give the roughness and metalness, so the material's own stay at 1
        Made.Material = FAssetId();
        Made.Images.Reset();
        Surface = FMeshMaterial();
        if (bLayered)
        {
            Surface.Metallic = 1.0f;
            Surface.Roughness = 1.0f;
        }
    }
    else if (bReload || Terrain.Material != Made.Material)
    {
        Made.Material = Terrain.Material;
        const TResult<FMaterial> Read = FMaterials::Load(*Registry, Terrain.Material);
        Surface = FMaterials::MakeMeshMaterial(Read.IsOk() ? Read.GetValue() : FMaterial());
        if (Read.IsError())
        {
            FLog::Warning(LogTerrain, "Terrain '{}' draws plain white under its layers: {}", Made.Terrain.GetName(),
                Read.GetError().Message);
        }
        TakeImages(Made);
    }
    Surface.Layers.SetNum(0);
    for (int32 Index = 0; Index < FMath::Min(Terrain.Layers.Num(), FMeshMaterial::MaxLayers); ++Index)
    {
        Surface.Layers.Add(Terrain.Layers[Index]);
    }
    if (!bLayered && Made.Images.IsSet())
    {
        Surface.Layers.Add(Made.Images.GetValue());
    }
    Surface.LayerWeights = Terrain.LayerWeights;
    Surface.MoreLayerWeights = Terrain.MoreLayerWeights;
    Surface.LayerSpan = Terrain.Size;
    Surface.LayerHeightBlend = Terrain.HeightBlend;
    Surface.LayerPaint.Clear();
    if (MTerrainPaintImages* const Images = Sculpts != nullptr ? Sculpts->GetPaintImages() : nullptr)
    {
        FTerrainPaintSource Source;
        Source.Owner = Made.Terrain.GetId().Guid.GetTypeHash();
        Source.Sculpt = Ground.Sculpt.Get();
        Source.Key = Made.PaintKey;
        Source.Columns = Ground.Columns;
        Source.Rows = Ground.Rows;
        Source.Surfaces = bLayered ? Surface.Layers.Num() : 0;
        Images->Show(Made.Paint, Source);
        if (Made.Paint.IsValid())
        {
            Surface.LayerPaint = Made.Paint->Images;
            Surface.PaintColumns = Ground.Columns;
            Surface.PaintRows = Ground.Rows;
        }
    }
    Surface.ColorMap = Terrain.ColorMap;
}

void MTerrain::TakeImages(FMade& Made)
{
    // Its color map covers the terrain once, so images that repeat go into a layer
    FMeshMaterial& Surface = Made.Surface;
    Made.Images.Reset();
    if (Surface.ColorMap.IsValid() || Surface.NormalMap.IsValid() || Surface.OrmMap.IsValid())
    {
        FMaterialLayer Images;
        Images.BaseColor = Surface.ColorMap;
        Images.Normal = Surface.NormalMap;
        Images.Orm = Surface.OrmMap;
        Images.Tiling = Surface.Tiling;
        Made.Images = Images;
    }
    Surface.NormalMap = FAssetId();
    Surface.OrmMap = FAssetId();
    Surface.Tiling = 1.0f;
}

void MTerrain::CutHoles(FMade& Made, FTerrainGround& Ground, TArrayView<const FAreaCapsule> HoleAreas)
{
    TArray<float> Values;
    for (const FAreaCapsule& Hole : HoleAreas)
    {
        Values.Append(TArray<float>{Hole.Start.X, Hole.Start.Y, Hole.End.X, Hole.End.Y, Hole.Radius});
    }
    const uint64 HolesKey = FHash::Floats(Made.Layout, Values) | 1;
    if (HolesKey != Made.HolesKey)
    {
        Made.HolesKey = HolesKey;
        TArray<uint8> Holes = FTerrainSurface::MakeHoles(Ground, HoleAreas);
        Made.Holes = Holes.IsEmpty() ? TSharedPtr<const TArray<uint8>>()
                                     : MakeShared<const TArray<uint8>>(MoveTemp(Holes));
        Ground.Holes = Made.Holes;
        Made.ChunkHoles.SetNum(Made.Across * Made.Down);
        for (int32 Chunk = 0; Chunk < Made.ChunkHoles.Num(); ++Chunk)
        {
            const TArray<uint8> Cut =
                FTerrainChunks::GetChunkHoles(Ground, Chunk % Made.Across, Chunk / Made.Across, Made.ChunkQuads);
            Made.ChunkHoles[Chunk] = FHash::Bytes(0, Cut);
        }
    }
    Ground.Holes = Made.Holes;
}

uint64 MTerrain::GetChunkKey(const FMade& Made, uint64 Seed, int32 Chunk)
{
    const FTerrainGround& Ground = *Made.Ground;
    uint64 Key = HashCombine(HashCombine(Seed, static_cast<uint64>(Chunk)), Made.ChunkHoles[Chunk]);
    const FTerrainRect Rect =
        FTerrainChunks::GetChunkRect(Ground, Chunk % Made.Across, Chunk / Made.Across, Made.ChunkQuads);
    if (Ground.Volumes.IsValid())
    {
        FVector2 Min;
        FVector2 Max;
        FTerrainVolumes::GetBox(Ground, Rect, Min, Max);
        Key = FTerrainVolumes::GetKey(Key, *Ground.Volumes, Min, Max);
    }
    return Made.SculptKey == 0 ? Key : FTerrainSculpts::GetKey(Key, *Ground.Sculpt, Rect);
}

void MTerrain::SetChunks(FMade& Made)
{
    // Only what a chunk is made from goes in its key, so a stroke builds the chunks under the brush and no others
    const TArray<float> Range = {Made.Ground->HeightRange.X, Made.Ground->HeightRange.Y};
    const uint64 Seed = FHash::Floats(HashCombine(Made.Layout, Made.PixelHash), Range);
    FPieceBuild Build = [Ground = Made.Ground, Across = Made.Across, Quads = Made.ChunkQuads](int32 Chunk)
    {
        return FTerrainChunks::Build(*Ground, Chunk % Across, Chunk / Across, Quads);
    };
    MMeshPartition& Chunks = Made.NextChunks.IsValid() ? *Made.NextChunks : *Made.Chunks;
    uint64 MaterialKey = 0;
    TArray<FMeshMaterial> Materials = MakeMaterials(Made, MaterialKey);
    Chunks.SetMaterials(MoveTemp(Materials), MaterialKey);
    Chunks.SetPieces(MakePieces(Made, Seed), MoveTemp(Build));
}

TArray<FMeshMaterial> MTerrain::MakeMaterials(const FMade& Made, uint64& OutKey)
{
    TArray<FMeshMaterial> Materials;
    Materials.Add(Made.Surface);
    OutKey = GetSurfaceHash(Made.Surface);
    if (!Made.Ground->Volumes.IsValid())
    {
        return Materials;
    }
    for (const int32 Surface : Made.Ground->Volumes->Surfaces)
    {
        // The walls of a cave lie under other ground, so what is painted there says nothing about them
        FMeshMaterial Wall = Made.Surface;
        Wall.Layers.SetNum(0);
        Wall.Layers.Add(Made.Surface.Layers[Surface - 1]);
        Wall.LayerWeights = FAssetId();
        Wall.MoreLayerWeights.Clear();
        Wall.LayerPaint.Clear();
        Materials.Add(MoveTemp(Wall));
        OutKey = HashCombine(OutKey, static_cast<uint64>(Surface));
    }
    return Materials;
}

TArray<FMeshPiece> MTerrain::MakePieces(const FMade& Made, uint64 Seed)
{
    TArray<FMeshPiece> Pieces;
    Pieces.SetNum(Made.Across * Made.Down);
    for (int32 Chunk = 0; Chunk < Pieces.Num(); ++Chunk)
    {
        Pieces[Chunk].Key = GetChunkKey(Made, Seed, Chunk);
        Pieces[Chunk].Origin =
            FTerrainChunks::GetChunkOrigin(*Made.Ground, Chunk % Made.Across, Chunk / Made.Across, Made.ChunkQuads);
    }
    return Pieces;
}

void MTerrain::SetCollision(MWorld& World, FMade& Made)
{
    // A height field is the smallest and fastest ground, but only the image alone is one, without caves
    const FTerrainComponent& Terrain = Made.Terrain.GetComponent<FTerrainComponent>();
    const FTerrainGround& Ground = *Made.Ground;
    const FAssetId OldCollider = Made.Collider;
    Made.Collider = FAssetId();
    if (Ground.Heights.IsValid() && Made.SculptKey == 0 && !Ground.Volumes.IsValid())
    {
        FAssetId Heights = Terrain.Heights;
        if (Ground.Holes.IsValid())
        {
            const uint64 Shape = HashCombine(HashCombine(Made.PixelHash, Made.HolesKey), 0xC011D3);
            Heights = FAssetId::FromHash(Shape);
            if (Heights != OldCollider)
            {
                FGrayImage Cut(Ground.Heights->Width, Ground.Heights->Height, Ground.Heights->Pixels);
                Cut.Holes = *Ground.Holes;
                Loader->AddHeightMap(Heights, MoveTemp(Cut));
            }
            Made.Collider = Heights;
            Loader->Acquire(Heights);
        }
        Made.Collision.Reset();
        SetHeightField(Made, Heights);
        Loader->Release(OldCollider);
        return;
    }
    SetHeightField(Made, FAssetId());
    Loader->Release(OldCollider);

    // An edited world has no bodies on it, so its strokes need not wait for collision
    if (World.GetType() == EWorldType::Edit)
    {
        return;
    }
    const TArray<float> Range = {Ground.HeightRange.X, Ground.HeightRange.Y};
    const uint64 Seed = FHash::Floats(HashCombine(HashCombine(Made.Layout, Made.PixelHash), 0xC011DE), Range);
    const bool bFirst = !Made.Collision.IsValid();
    if (bFirst)
    {
        Made.Collision = MakeUnique<MMeshPartition>(Jobs, *Loader, EPieceUse::Collide);
    }
    FPieceBuild Build = [Shared = Made.Ground, Across = Made.Across, Quads = Made.ChunkQuads](int32 Chunk)
    {
        return FTerrainChunks::BuildCollision(*Shared, Chunk % Across, Chunk / Across, Quads);
    };
    Made.Collision->SetPieces(MakePieces(Made, Seed), MoveTemp(Build));
    if (!bFirst)
    {
        return;
    }

    // New ground must be there before anything falls through it; later changes come as they are built
    Made.Collision->Finish();
    for (int32 Chunk = 0; Chunk < Made.Collision->Num(); ++Chunk)
    {
        SetChunkCollider(Made, Chunk);
    }
}

void MTerrain::SetChunkCollider(const FMade& Made, int32 Chunk)
{
    const MEntity Child = FindChunk(Made, Chunk);
    FCollider3DComponent Wanted;
    Wanted.Shape = ECollider3DShape::Mesh;
    Wanted.Mesh = Made.Collision->GetMesh(Chunk);
    Wanted.Friction = Made.Terrain.GetComponent<FTerrainComponent>().Friction;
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

void MTerrain::SetHeightField(FMade& Made, FAssetId Heights)
{
    // The chunks collide on their own when there is no height field, and the other way around
    const bool bField = Heights.IsValid();
    for (const MEntity Child : FGeneratedChildren::Gather(Made.Terrain))
    {
        const bool bCollider = Child.GetComponent<FGeneratedComponent>().Key == ColliderKey;
        if (bCollider && !bField)
        {
            Child.Destroy();
        }
        else if (!bCollider && bField && Child.HasComponent<FCollider3DComponent>())
        {
            Child.RemoveComponent<FCollider3DComponent>();
        }
    }
    if (!bField)
    {
        return;
    }
    const FTerrainComponent& Terrain = Made.Terrain.GetComponent<FTerrainComponent>();
    const MEntity Collision = FGeneratedChildren::FindOrMake(
        Made.Terrain, ColliderKey, FString::Format("{} Collision", Made.Terrain.GetName()));
    const FCollider3DComponent* const Had = Collision.FindComponent<FCollider3DComponent>();
    FCollider3DComponent Wanted;
    Wanted.Shape = ECollider3DShape::HeightField;
    Wanted.Size = FVector(Terrain.Size.X, Terrain.Size.Y, 0.0f);
    Wanted.HeightMap = Heights;
    Wanted.HeightRange = Terrain.HeightRange;
    Wanted.Friction = Terrain.Friction;
    if (Had == nullptr)
    {
        Collision.AddComponent(Wanted);
    }
    else if (*Had != Wanted)
    {
        Collision.EditComponent<FCollider3DComponent>() = Wanted;
    }
}

void MTerrain::FinishBuilds()
{
    for (FMade& Made : Terrains)
    {
        if (!Made.Terrain.IsValid() || !Made.Ground.IsValid())
        {
            continue;
        }
        if (Made.Collision.IsValid())
        {
            for (const int32 Chunk : Made.Collision->Update())
            {
                SetChunkCollider(Made, Chunk);
            }
        }
        if (Made.NextChunks.IsValid())
        {
            // New chunks lie elsewhere than the old ones, so they show together
            (void)Made.NextChunks->Update();
            if (!Made.NextChunks->HasEveryMesh())
            {
                continue;
            }
            const TUniquePtr<MMeshPartition> Old = MoveTemp(Made.Chunks);
            Made.Chunks = MoveTemp(Made.NextChunks);
            Made.NextChunks.Reset();
            for (const MEntity Child : FGeneratedChildren::Gather(Made.Terrain))
            {
                const uint64 Key = Child.GetComponent<FGeneratedComponent>().Key;
                if (Key != ColliderKey && Key >= static_cast<uint64>(Made.Chunks->Num()))
                {
                    Child.Destroy();
                }
            }
            for (int32 Chunk = 0; Chunk < Made.Chunks->Num(); ++Chunk)
            {
                ShowChunk(Made, Chunk);
            }
            continue;
        }
        for (const int32 Chunk : Made.Chunks->Update())
        {
            ShowChunk(Made, Chunk);
        }
    }
}

void MTerrain::ShowChunk(const FMade& Made, int32 Chunk)
{
    const MEntity Child = FindChunk(Made, Chunk);
    const FAssetId Mesh = Made.Chunks->GetMesh(Chunk);
    if (Child.HasComponent<FStaticMeshComponent>())
    {
        Child.SetIfChanged(&FStaticMeshComponent::Mesh, Mesh);
    }
    else
    {
        Child.AddComponent<FStaticMeshComponent>().Mesh = Mesh;
    }
}

MEntity MTerrain::FindChunk(const FMade& Made, int32 Chunk)
{
    const MEntity Child = FGeneratedChildren::FindOrMake(
        Made.Terrain, static_cast<uint64>(Chunk), FString::Format("{} Chunk {}", Made.Terrain.GetName(), Chunk));
    const FVector Origin =
        FTerrainChunks::GetChunkOrigin(*Made.Ground, Chunk % Made.Across, Chunk / Made.Across, Made.ChunkQuads);
    if (Child.GetComponent<FTransformComponent>().Local.Location != Origin)
    {
        Child.EditComponent<FTransformComponent>().Local.Location = Origin;
    }
    return Child;
}

void MTerrain::SetViews(MWorld& World, FMade& Made)
{
    // While editing, all of the ground can be sculpted, so all of it keeps every level
    TArray<FDetailView> Views;
    const float Pixels = Made.Terrain.IsValid() && Made.Terrain.HasComponent<FTerrainComponent>()
        ? Made.Terrain.GetComponent<FTerrainComponent>().DetailError
        : 0.0f;
    const MEntity Camera =
        World.GetType() != EWorldType::Edit && Pixels > 0.0f ? World.FindViewCamera() : MEntity();
    if (Camera.IsValid())
    {
        Views.Add(FCameras::GetDetailView(Camera, Pixels).ToLocal(Made.Terrain.ComputeWorldTransform()));
    }
    for (MMeshPartition* const Chunks : {Made.Chunks.Get(), Made.NextChunks.Get()})
    {
        if (Chunks != nullptr)
        {
            Chunks->SetViews(Views);
        }
    }
}

void MTerrain::ReleaseAll(FMade& Made)
{
    Made.Chunks.Reset();
    Made.NextChunks.Reset();
    Made.Collision.Reset();
    if (Loader != nullptr)
    {
        Loader->Release(Made.Collider);
    }
    if (Sculpts != nullptr)
    {
        Sculpts->Release(Made.Sculpt);
        if (Sculpts->GetPaintImages() != nullptr)
        {
            Sculpts->GetPaintImages()->Release(Made.Paint);
        }
    }
    Made.Collider = FAssetId();
    Made.Sculpt = FAssetId();
}

uint64 MTerrain::GetSurfaceHash(const FMeshMaterial& Surface)
{
    const TArray<float> Values = {
        Surface.BaseColor.R,
        Surface.BaseColor.G,
        Surface.BaseColor.B,
        Surface.Metallic,
        Surface.Roughness,
        Surface.Emissive.R,
        Surface.Emissive.G,
        Surface.Emissive.B,
        Surface.Square,
        Surface.LayerSpan.X,
        Surface.LayerSpan.Y,
        Surface.LayerHeightBlend,
        static_cast<float>(Surface.PaintColumns),
        static_cast<float>(Surface.PaintRows),
    };
    uint64 Seed = HashCombine(Surface.LayerWeights.GetTypeHash(), Surface.ColorMap.GetTypeHash());
    for (const TArray<FAssetId>* const Images : {&Surface.MoreLayerWeights, &Surface.LayerPaint})
    {
        for (const FAssetId Image : *Images)
        {
            Seed = HashCombine(Seed, Image.GetTypeHash());
        }
        Seed = HashCombine(Seed, static_cast<uint64>(Images->Num()));
    }
    for (const FMaterialLayer& Layer : Surface.Layers)
    {
        Seed = HashCombine(HashCombine(Seed, Layer.BaseColor.GetTypeHash()),
            HashCombine(Layer.Normal.GetTypeHash(), Layer.Orm.GetTypeHash()));
        Seed = HashCombine(HashCombine(Seed, FMath::BitCast<uint32>(Layer.Tiling)), FMath::BitCast<uint32>(Layer.Color));
        Seed = HashCombine(HashCombine(Seed, FMath::BitCast<uint32>(Layer.Roughness)), Layer.bWrapSteep ? 1 : 0);
    }
    return FHash::Floats(HashCombine(Seed, FMath::BitCast<uint32>(Surface.LineColor)), Values);
}
