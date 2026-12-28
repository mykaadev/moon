#include "Terrain/Subsystems/STerrainSubsystem.h"

#include "Assets/Materials/Libraries/LMaterialsLibrary.h"
#include "Assets/Objects/MAssetLoader.h"
#include "Assets/Registries/MAssetRegistry.h"
#include "Core/Jobs/Objects/MJobSystem.h"
#include "Core/Misc/Libraries/LHashLibrary.h"
#include "Core/Profiling/Libraries/LTraceLibrary.h"
#include "Physics3D/Components/CCollider3DComponent.h"
#include "Terrain/Components/CAreaComponent.h"
#include "Terrain/Components/CTerrainComponent.h"
#include "Terrain/Components/CTerrainModifierComponent.h"
#include "Terrain/Components/CTerrainVolumeComponent.h"
#include "Terrain/Libraries/LAreasLibrary.h"
#include "Terrain/Libraries/LTerrainChunksLibrary.h"
#include "Terrain/Libraries/LTerrainPaintsLibrary.h"
#include "Terrain/Libraries/LTerrainSculptsLibrary.h"
#include "Terrain/Libraries/LTerrainSurfaceLibrary.h"
#include "Terrain/Libraries/LTerrainVolumesLibrary.h"
#include "Terrain/Subsystems/STerrainSculptsSubsystem.h"
#include "World/Components/CGeneratedComponent.h"
#include "World/Components/CStaticMeshComponent.h"
#include "World/Components/CTransformComponent.h"
#include "World/Debug/Libraries/LDebugLinesLibrary.h"
#include "World/Debug/Subsystems/SDebugDrawSubsystem.h"
#include "World/Libraries/LCamerasLibrary.h"
#include "World/Libraries/LGeneratedChildrenLibrary.h"
#include "World/Objects/MWorld.h"
#include "World/Registries/MComponentRegistry.h"
#include "World/Splines/Components/CSplineComponent.h"

static constexpr FLogCategory LogTerrain = FLogCategory("Terrain");

/** The spacing of the area outline points, and how far above the ground they float */
static constexpr float AreaLineSpacing = 150.0f;
static constexpr float AreaLineLift = 25.0f;

void STerrainSubsystem::RegisterSubsystem(MComponentRegistry& Types)
{
    FSubsystemType Type;
    Type.Group = ETickGroup::PrePhysics;
    Type.UsedWith = {&LReflectionLibrary::GetStruct<CTerrainComponent>()};
    Type.bInEditor = true;
    Types.RegisterSubsystem<STerrainSubsystem>(MoveTemp(Type));
}

void STerrainSubsystem::Initialize(MSession& Session)
{
    Jobs = Session.FindSubsystem<MJobSystem>();
    Loader = Session.FindSubsystem<MAssetLoader>();
    Registry = Session.FindSubsystem<MAssetRegistry>();
    Sculpts = Session.FindSubsystem<STerrainSculptsSubsystem>();
    if (Sculpts == nullptr)
    {
        // A tool or a test may start only some subsystems, and its terrain has ground all the same
        OwnSculpts = MakeUnique<STerrainSculptsSubsystem>();
        OwnSculpts->Initialize(Session);
        Sculpts = OwnSculpts.Get();
    }
}

STerrainSubsystem::~STerrainSubsystem()
{
    for (FMade& Made : Terrains)
    {
        ReleaseAll(Made);
    }
}

void STerrainSubsystem::OnStart(MWorld& World)
{
    // Before the first physics step, so the ground is there from the start
    Changes = World.WatchChanges<CTerrainComponent, CAreaComponent, CTerrainModifierComponent, CTerrainVolumeComponent, CSplineComponent>();
    Refresh(World);
    FinishBuilds();
    static_cast<void>(World.TakeChanges(Changes));
}

void STerrainSubsystem::OnUpdate(MWorld& World, float)
{
    for (FMade& Made : Terrains)
    {
        SetViews(World, Made);
    }
    FinishBuilds();
    const bool bSculpted = Sculpts != nullptr && Sculpts->GetRevision() != SeenSculpts;
    if (!World.TakeChanges(Changes).IsEmpty() || bSculpted || HaveModifiersChanged() || HaveMaterialsChanged())
    {
        Refresh(World);
    }
}

void STerrainSubsystem::OnEditUpdate(MWorld& World, float)
{
    Refresh(World);
    FinishBuilds();
}

bool STerrainSubsystem::HaveMaterialsChanged() const
{
    return Registry != nullptr && Registry->GetChangedAssets(SeenAssets).ContainsByPredicate([this](FAssetId Id)
    {
        const FAssetEntry* const Entry = Registry->FindAsset(Id);
        return Entry != nullptr && Entry->Type == FAssetsAssetTypes::Material;
    });
}

bool STerrainSubsystem::HaveModifiersChanged()
{
    // Moving an entity is no change of its components, so those of the few modifiers and holes are looked at
    bool bChanged = false;
    for (const FMade& Made : Terrains)
    {
        if (!Made.Terrain.IsValid())
        {
            continue;
        }
        if (Made.Modifiers.IsValid() && !Made.Modifiers->IsEmpty())
        {
            bChanged = Made.Modifiers->Gather(Made.Terrain) || bChanged;
        }
        if (!Made.HoleAreas.IsEmpty())
        {
            bChanged = LAreasLibrary::GatherHoles(Made.Terrain) != Made.HoleAreas || bChanged;
        }
    }
    return bChanged;
}

bool STerrainSubsystem::IsLoading() const
{
    return Terrains.ContainsByPredicate([](const FMade& Made)
    {
        return Made.NextChunks.IsValid() || (Made.Chunks.IsValid() && Made.Chunks->IsBuilding())
            || (Made.Collision.IsValid() && Made.Collision->IsBuilding());
    });
}

TSharedPtr<const FTerrainGround> STerrainSubsystem::FindGround(FEntity Terrain) const
{
    const FMade* const Made = FindMade(Terrain);
    return Made != nullptr ? Made->Ground : TSharedPtr<const FTerrainGround>();
}

TOptional<float> STerrainSubsystem::FindHeight(FEntity Terrain, FVector2 Point, FEntity Ignored) const
{
    const FMade* const Made = FindMade(Terrain);
    if (Made == nullptr || !Made->Ground.IsValid())
    {
        return {};
    }
    if (!Made->Ground->bModified || !Made->Modifiers.IsValid())
    {
        return LTerrainSurfaceLibrary::SampleHeight(*Made->Ground, Point);
    }
    const TResult<FTerrainGround> Sculpted = Sculpts->GetGround(Terrain.GetComponent<CTerrainComponent>());
    if (Sculpted.IsError())
    {
        return {};
    }
    return Made->Modifiers->SampleHeight(*Sculpted, Point, Ignored);
}

int32 STerrainSubsystem::GetBuildCount(FEntity Terrain) const
{
    const FMade* const Made = FindMade(Terrain);
    if (Made == nullptr)
    {
        return 0;
    }
    return (Made->Chunks.IsValid() ? Made->Chunks->GetBuildCount() : 0)
        + (Made->NextChunks.IsValid() ? Made->NextChunks->GetBuildCount() : 0);
}

const STerrainSubsystem::FMade* STerrainSubsystem::FindMade(FEntity Entity) const
{
    return Terrains.FindByPredicate([Entity](const FMade& Made)
    {
        return Made.Terrain == Entity;
    });
}

void STerrainSubsystem::AddDebugShapes(MWorld&, const SDebugDrawSubsystem& Debug, float, TArray<FDebugShape>& Out) const
{
    if (!Debug.IsShown(LAreasLibrary::Category))
    {
        return;
    }
    for (const FMade& Made : Terrains)
    {
        if (!Made.Terrain.IsValid() || !Made.Ground.IsValid() || !Made.Terrain.HasComponent<CTerrainComponent>())
        {
            continue;
        }

        // Each outline follows the ground, a little above it so the surface does not hide it
        const FTransform Space = Made.Terrain.ComputeWorldTransform();
        for (const FAreaCapsule& Area : LAreasLibrary::GatherHoles(Made.Terrain))
        {
            const TArray<FVector2> Points = LAreasLibrary::GetOutline(Area, AreaLineSpacing);
            TArray<FVector> Outline;
            Outline.Reserve(Points.Num());
            for (const FVector2 Point : Points)
            {
                const float Height = LTerrainSurfaceLibrary::SampleHeight(*Made.Ground, Point) + AreaLineLift;
                Outline.Add(Space.TransformPosition(FVector(Point.X, Point.Y, Height)));
            }
            LDebugLinesLibrary::AddLoop(Out, LAreasLibrary::Color, Outline, 3.0f);
        }
    }
}

void STerrainSubsystem::Refresh(MWorld& World)
{
    SeenSculpts = Sculpts != nullptr ? Sculpts->GetRevision() : 0;
    TArray<FEntity> Sources;
    World.Each<CTerrainComponent>([&Sources](FEntity Entity, const CTerrainComponent&)
    {
        if (Entity.IsActive() && Entity.HasComponent<CTransformComponent>())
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
            LGeneratedChildrenLibrary::DestroyAll(Made.Terrain);
        }
        ReleaseAll(Made);
        Terrains.RemoveAt(Index);
    }

    // The others are made again when what their ground is made from changed
    const bool bReload = HaveMaterialsChanged();
    SeenAssets = Registry != nullptr ? Registry->GetChangeCount() : 0;
    for (const FEntity Source : Sources)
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

void STerrainSubsystem::RefreshTerrain(MWorld& World, FMade& Made, bool bReload)
{
    FTerrainGround Ground;
    if (!ReadGround(Made, Ground))
    {
        return;
    }
    UpdateSurface(Made, Ground, bReload);
    const CTerrainComponent& Terrain = Made.Terrain.GetComponent<CTerrainComponent>();
    const int32 ChunkQuads = LTerrainChunksLibrary::GetChunkQuads(Terrain.ChunkQuads);
    const TArray<float> Places = {
        Ground.Size.X,
        Ground.Size.Y,
        static_cast<float>(ChunkQuads),
        static_cast<float>(Ground.Columns),
        static_cast<float>(Ground.Rows),
    };
    const uint64 Layout = LHashLibrary::Floats(1, Places) | 1;

    // The shape, then the friction, the surface and the hole areas; never 0, which means not made
    Made.HoleAreas = LAreasLibrary::GatherHoles(Made.Terrain);
    TArray<float> Values = {Ground.HeightRange.X, Ground.HeightRange.Y, Terrain.Friction};
    for (const FAreaCapsule& Hole : Made.HoleAreas)
    {
        Values.Append(TArray<float>{Hole.Start.X, Hole.Start.Y, Hole.End.X, Hole.End.Y, Hole.Radius});
    }
    const uint64 VolumeKey = Ground.Volumes.IsValid() ? Ground.Volumes->Key : 0;
    const uint64 Shape = HashCombine(HashCombine(HashCombine(Layout, Made.PixelHash), Made.SculptKey), VolumeKey);
    const uint64 Inputs = LHashLibrary::Floats(HashCombine(Shape, GetSurfaceHash(Made.Surface)), Values) | 1;
    if (Inputs == Made.Inputs)
    {
        return;
    }
    Made.Inputs = Inputs;
    Made.Problem.Clear();
    if (Terrain.Layers.Num() > FMeshMaterial::MaxLayers)
    {
        LLogLibrary::WarningOnChange(LogTerrain, Made.Problem,
            FString::Format("Terrain '{}' has {} layers; it blends only the first {}.", Made.Terrain.GetName(),
                Terrain.Layers.Num(), FMeshMaterial::MaxLayers));
    }
    else if ((Ground.Columns - 1) % ChunkQuads != 0 || (Ground.Rows - 1) % ChunkQuads != 0)
    {
        LLogLibrary::WarningOnChange(LogTerrain, Made.Problem,
            FString::Format("The {} by {} squares of terrain '{}' do not divide into chunks of {}, so the last chunks "
                            "repeat its last row and column.",
                Ground.Columns - 1, Ground.Rows - 1, Made.Terrain.GetName(), ChunkQuads));
    }
    if (Layout != Made.Layout)
    {
        Made.Layout = Layout;
        Made.ChunkQuads = ChunkQuads;
        Made.Across = LTerrainChunksLibrary::GetChunkCount(Ground.Columns, ChunkQuads);
        Made.Down = LTerrainChunksLibrary::GetChunkCount(Ground.Rows, ChunkQuads);
        Made.HolesKey = 0;
        Made.NextChunks = MakeUnique<MMeshPartition>(Jobs, *Loader);
        Made.Collision.Reset();
    }
    CutHoles(Made, Ground);
    Made.Ground = MakeShared<const FTerrainGround>(MoveTemp(Ground));
    SetChunks(Made);
    SetViews(World, Made);
    SetCollision(World, Made);
    ENGINE_TRACE_COUNTER("Terrain.Chunks", Made.Across * Made.Down);
}

bool STerrainSubsystem::ReadGround(FMade& Made, FTerrainGround& Ground)
{
    const CTerrainComponent& Terrain = Made.Terrain.GetComponent<CTerrainComponent>();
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
        LLogLibrary::WarningOnChange(LogTerrain, Made.Problem,
            FString::Format("Terrain '{}' has no ground: {}", Made.Terrain.GetName(), Read.GetError().Message));
        return false;
    }
    Ground = Read.StealValue();
    if (!Made.Modifiers.IsValid())
    {
        Made.Modifiers = MakeUnique<MTerrainModifiers>();
    }
    (void)Made.Modifiers->Gather(Made.Terrain);
    Made.Modifiers->AddVolumes(Ground, Terrain.CaveDetail, LMathLibrary::Min(Terrain.Layers.Num(), FMeshMaterial::MaxLayers));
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
        Made.SculptKey = Ground.Sculpt.IsValid() && LTerrainSculptsLibrary::HasMoved(*Ground.Sculpt)
            ? LTerrainSculptsLibrary::GetShapeKey(*Ground.Sculpt)
            : 0;
        Made.PaintKey = Ground.Sculpt.IsValid() ? LTerrainPaintsLibrary::GetKey(*Ground.Sculpt) : 0;
    }
    return true;
}

void STerrainSubsystem::UpdateSurface(FMade& Made, const FTerrainGround& Ground, bool bReload) const
{
    const CTerrainComponent& Terrain = Made.Terrain.GetComponent<CTerrainComponent>();
    const bool bLayered = !Terrain.Layers.IsEmpty();
    FMeshMaterial& Surface = Made.Surface;
    if (!Terrain.Material.IsValid() || Registry == nullptr)
    {
        // With layers, their images give the roughness and metalness, so the material's own stay at 1
        Made.Material = FAssetId();
        Made.Images.Reset();
        Made.bGraph = false;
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
        const TResult<FMaterial> Read = LMaterialsLibrary::Load(*Registry, Terrain.Material);
        Surface = LMaterialsLibrary::MakeMeshMaterial(Read.IsOk() ? Read.GetValue() : FMaterial());
        Made.bGraph = Read.IsOk() && Read->Graph.IsValid();
        if (Read.IsError())
        {
            LLogLibrary::Warning(LogTerrain, "Terrain '{}' draws plain white under its layers: {}", Made.Terrain.GetName(),
                Read.GetError().Message);
        }
        TakeImages(Made);
    }
    ShowGraphMaterial(Made, Made.bGraph && !bLayered ? Terrain.Material : FAssetId());
    Surface.Layers.SetNum(0);
    for (int32 Index = 0; Index < LMathLibrary::Min(Terrain.Layers.Num(), FMeshMaterial::MaxLayers); ++Index)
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

void STerrainSubsystem::TakeImages(FMade& Made)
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

void STerrainSubsystem::CutHoles(FMade& Made, FTerrainGround& Ground)
{
    TArray<float> Values;
    for (const FAreaCapsule& Hole : Made.HoleAreas)
    {
        Values.Append(TArray<float>{Hole.Start.X, Hole.Start.Y, Hole.End.X, Hole.End.Y, Hole.Radius});
    }
    const uint64 HolesKey = LHashLibrary::Floats(Made.Layout, Values) | 1;
    if (HolesKey != Made.HolesKey)
    {
        Made.HolesKey = HolesKey;
        TArray<uint8> Holes = LTerrainSurfaceLibrary::MakeHoles(Ground, Made.HoleAreas);
        Made.Holes = Holes.IsEmpty() ? TSharedPtr<const TArray<uint8>>()
                                     : MakeShared<const TArray<uint8>>(MoveTemp(Holes));
        Ground.Holes = Made.Holes;
        Made.ChunkHoles.SetNum(Made.Across * Made.Down);
        for (int32 Chunk = 0; Chunk < Made.ChunkHoles.Num(); ++Chunk)
        {
            const TArray<uint8> Cut =
                LTerrainChunksLibrary::GetChunkHoles(Ground, Chunk % Made.Across, Chunk / Made.Across, Made.ChunkQuads);
            Made.ChunkHoles[Chunk] = LHashLibrary::Bytes(0, Cut);
        }
    }
    Ground.Holes = Made.Holes;
}

uint64 STerrainSubsystem::GetChunkKey(const FMade& Made, uint64 Seed, int32 Chunk)
{
    const FTerrainGround& Ground = *Made.Ground;
    uint64 Key = HashCombine(HashCombine(Seed, static_cast<uint64>(Chunk)), Made.ChunkHoles[Chunk]);
    const FTerrainRect Rect =
        LTerrainChunksLibrary::GetChunkRect(Ground, Chunk % Made.Across, Chunk / Made.Across, Made.ChunkQuads);
    if (Ground.Volumes.IsValid())
    {
        FVector2 Min;
        FVector2 Max;
        LTerrainVolumesLibrary::GetBox(Ground, Rect, Min, Max);
        Key = LTerrainVolumesLibrary::GetKey(Key, *Ground.Volumes, Min, Max);
    }
    return Made.SculptKey == 0 ? Key : LTerrainSculptsLibrary::GetKey(Key, *Ground.Sculpt, Rect);
}

void STerrainSubsystem::SetChunks(FMade& Made)
{
    // Only what a chunk is made from goes in its key, so a stroke builds the chunks under the brush and no others
    const TArray<float> Range = {Made.Ground->HeightRange.X, Made.Ground->HeightRange.Y};
    const uint64 Seed = LHashLibrary::Floats(HashCombine(Made.Layout, Made.PixelHash), Range);
    FPieceBuild Build = [Ground = Made.Ground, Across = Made.Across, Quads = Made.ChunkQuads](int32 Chunk)
    {
        return LTerrainChunksLibrary::Build(*Ground, Chunk % Across, Chunk / Across, Quads);
    };
    MMeshPartition& Chunks = Made.NextChunks.IsValid() ? *Made.NextChunks : *Made.Chunks;
    uint64 MaterialKey = 0;
    TArray<FMeshMaterial> Materials = MakeMaterials(Made, MaterialKey);
    Chunks.SetMaterials(MoveTemp(Materials), MaterialKey);
    Chunks.SetPieces(MakePieces(Made, Seed), MoveTemp(Build));
}

TArray<FMeshMaterial> STerrainSubsystem::MakeMaterials(const FMade& Made, uint64& OutKey)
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

TArray<FMeshPiece> STerrainSubsystem::MakePieces(const FMade& Made, uint64 Seed)
{
    TArray<FMeshPiece> Pieces;
    Pieces.SetNum(Made.Across * Made.Down);
    for (int32 Chunk = 0; Chunk < Pieces.Num(); ++Chunk)
    {
        Pieces[Chunk].Key = GetChunkKey(Made, Seed, Chunk);
        Pieces[Chunk].Origin =
            LTerrainChunksLibrary::GetChunkOrigin(*Made.Ground, Chunk % Made.Across, Chunk / Made.Across, Made.ChunkQuads);
    }
    return Pieces;
}

void STerrainSubsystem::SetCollision(MWorld& World, FMade& Made)
{
    // A height field is the smallest and fastest ground, but only the image alone is one, without caves
    const CTerrainComponent& Terrain = Made.Terrain.GetComponent<CTerrainComponent>();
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
    const uint64 Seed = LHashLibrary::Floats(HashCombine(HashCombine(Made.Layout, Made.PixelHash), 0xC011DE), Range);
    const bool bFirst = !Made.Collision.IsValid();
    if (bFirst)
    {
        Made.Collision = MakeUnique<MMeshPartition>(Jobs, *Loader, EPieceUse::Collide);
    }
    FPieceBuild Build = [Shared = Made.Ground, Across = Made.Across, Quads = Made.ChunkQuads](int32 Chunk)
    {
        return LTerrainChunksLibrary::BuildCollision(*Shared, Chunk % Across, Chunk / Across, Quads);
    };
    Made.Collision->SetPieces(MakePieces(Made, Seed), MoveTemp(Build));
    if (!bFirst)
    {
        // Chunks that are built anew take the friction then, the others now
        for (int32 Chunk = 0; Chunk < Made.Collision->Num(); ++Chunk)
        {
            const FEntity Child = FindChunk(Made, Chunk);
            if (Child.HasComponent<CCollider3DComponent>())
            {
                Child.SetIfChanged(&CCollider3DComponent::Friction, Terrain.Friction);
            }
        }
        return;
    }

    // New ground must be there before anything falls through it; later changes come as they are built
    Made.Collision->Finish();
    for (int32 Chunk = 0; Chunk < Made.Collision->Num(); ++Chunk)
    {
        SetChunkCollider(Made, Chunk);
    }
}

void STerrainSubsystem::SetChunkCollider(FMade& Made, int32 Chunk)
{
    const FEntity Child = FindChunk(Made, Chunk);
    CCollider3DComponent Wanted;
    Wanted.Shape = ECollider3DShape::Mesh;
    Wanted.Mesh = Made.Collision->GetMesh(Chunk);
    Wanted.Friction = Made.Terrain.GetComponent<CTerrainComponent>().Friction;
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

void STerrainSubsystem::SetHeightField(FMade& Made, FAssetId Heights)
{
    // The chunks collide on their own when there is no height field, and the other way around
    const bool bField = Heights.IsValid();
    for (const FEntity Child : LGeneratedChildrenLibrary::Gather(Made.Terrain))
    {
        const bool bCollider = Child.GetComponent<CGeneratedComponent>().Key == ColliderKey;
        if (bCollider && !bField)
        {
            Child.Destroy();
        }
        else if (!bCollider && bField && Child.HasComponent<CCollider3DComponent>())
        {
            Child.RemoveComponent<CCollider3DComponent>();
        }
    }
    if (!bField)
    {
        return;
    }
    const CTerrainComponent& Terrain = Made.Terrain.GetComponent<CTerrainComponent>();
    const FEntity Collision = LGeneratedChildrenLibrary::FindOrMake(
        Made.Terrain, ColliderKey, FString::Format("{} Collision", Made.Terrain.GetName()));
    const CCollider3DComponent* const Had = Collision.FindComponent<CCollider3DComponent>();
    CCollider3DComponent Wanted;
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
        Collision.EditComponent<CCollider3DComponent>() = Wanted;
    }
}

void STerrainSubsystem::FinishBuilds()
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
            LGeneratedChildrenLibrary::DestroyFrom(Made.Terrain, Made.Chunks->Num(), ColliderKey);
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

void STerrainSubsystem::ShowGraphMaterial(FMade& Made, FAssetId Id)
{
    if (Made.GraphMaterial == Id)
    {
        return;
    }
    Made.GraphMaterial = Id;
    for (const FEntity Child : LGeneratedChildrenLibrary::Gather(Made.Terrain))
    {
        if (Child.HasComponent<CStaticMeshComponent>())
        {
            Child.SetIfChanged(&CStaticMeshComponent::Material, Id);
        }
    }
}

void STerrainSubsystem::ShowChunk(FMade& Made, int32 Chunk)
{
    const FEntity Child = FindChunk(Made, Chunk);
    LGeneratedChildrenLibrary::SetMesh(Child, Made.Chunks->GetMesh(Chunk));
    Child.SetIfChanged(&CStaticMeshComponent::Material, Made.GraphMaterial);
}

FEntity STerrainSubsystem::FindChunk(FMade& Made, int32 Chunk)
{
    if (!Made.Children.IsValidIndex(Chunk))
    {
        // Listed once, since a walk through all children for each chunk would take long on a large terrain
        Made.Children.SetNum(Made.Across * Made.Down);
        for (const FEntity Child : LGeneratedChildrenLibrary::Gather(Made.Terrain))
        {
            const uint64 Key = Child.GetComponent<CGeneratedComponent>().Key;
            if (Key < static_cast<uint64>(Made.Children.Num()))
            {
                Made.Children[static_cast<int32>(Key)] = Child;
            }
        }
    }
    FEntity& Child = Made.Children[Chunk];
    if (!Child.IsValid())
    {
        Child = LGeneratedChildrenLibrary::Make(
            Made.Terrain, static_cast<uint64>(Chunk), FString::Format("{} Chunk {}", Made.Terrain.GetName(), Chunk));
    }
    const FVector Origin =
        LTerrainChunksLibrary::GetChunkOrigin(*Made.Ground, Chunk % Made.Across, Chunk / Made.Across, Made.ChunkQuads);
    LGeneratedChildrenLibrary::SetLocation(Child, Origin);
    return Child;
}

void STerrainSubsystem::SetViews(MWorld& World, FMade& Made)
{
    // While editing, all of the ground can be sculpted, so all of it keeps every level
    TArray<FDetailView> Views;
    const float Pixels = Made.Terrain.IsValid() && Made.Terrain.HasComponent<CTerrainComponent>()
        ? Made.Terrain.GetComponent<CTerrainComponent>().DetailError
        : 0.0f;
    const FEntity Camera =
        World.GetType() != EWorldType::Edit && Pixels > 0.0f ? World.FindViewCamera() : FEntity();
    if (Camera.IsValid())
    {
        Views.Add(LCamerasLibrary::GetDetailView(Camera, Pixels).ToLocal(Made.Terrain.ComputeWorldTransform()));
    }
    for (MMeshPartition* const Chunks : {Made.Chunks.Get(), Made.NextChunks.Get()})
    {
        if (Chunks != nullptr)
        {
            Chunks->SetViews(Views);
        }
    }
}

void STerrainSubsystem::ReleaseAll(FMade& Made)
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

uint64 STerrainSubsystem::GetSurfaceHash(const FMeshMaterial& Surface)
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
        Seed = HashCombine(HashCombine(Seed, LMathLibrary::BitCast<uint32>(Layer.Tiling)), LMathLibrary::BitCast<uint32>(Layer.Color));
        Seed = HashCombine(HashCombine(Seed, LMathLibrary::BitCast<uint32>(Layer.Roughness)), Layer.bWrapSteep ? 1 : 0);
    }
    return LHashLibrary::Floats(HashCombine(Seed, LMathLibrary::BitCast<uint32>(Surface.LineColor)), Values);
}
