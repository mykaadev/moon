#include "Terrain/MTerrain.h"

#include "Assets/MAssetLoader.h"
#include "Assets/MAssetRegistry.h"
#include "Components/Data/Components.h"
#include "Components/Library/FGeneratedChildren.h"
#include "Components/MComponentRegistry.h"
#include "Debug/Library/FDebugLines.h"
#include "Debug/MDebugDraw.h"
#include "Jobs/MJobSystem.h"
#include "Materials/Library/FMaterials.h"
#include "Misc/Library/FHash.h"
#include "Physics3D/Components/Physics3DComponents.h"
#include "Profiling/Library/FTrace.h"
#include "Profiling/MTraceScope.h"
#include "Terrain/Components/TerrainComponents.h"
#include "Terrain/Library/FAreas.h"
#include "Terrain/Library/FTerrainChunks.h"
#include "World/MWorld.h"

static constexpr FLogCategory LogTerrain = FLogCategory("Terrain");

/** The spacing of the area outline points, and how far above the ground they float */
static constexpr float AreaLineSpacing = 150.0f;
static constexpr float AreaLineLift = 25.0f;

void MTerrain::RegisterComponents(MComponentRegistry& Types)
{
    Types.Register<FTerrainComponent>();
    Types.Register<FAreaComponent>();
}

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
}

MTerrain::~MTerrain()
{
    for (FMade& Made : Terrains)
    {
        if (Jobs != nullptr && Made.Job.IsValid())
        {
            Jobs->Wait(Made.Job);
        }
        ReleaseAll(Made);
    }
}

void MTerrain::OnStart(MWorld& World)
{
    // Before the first physics step, so the collider is there from the start
    Changes = World.WatchChanges<FTerrainComponent, FAreaComponent>();
    Refresh(World);
    FinishBuilds();
    static_cast<void>(World.TakeChanges(Changes));
}

void MTerrain::OnUpdate(MWorld& World, float)
{
    FinishBuilds();
    if (!World.TakeChanges(Changes).IsEmpty())
    {
        Refresh(World);
    }
}

void MTerrain::OnEditUpdate(MWorld& World, float)
{
    // A build shown first lets its terrain be made again in the same frame
    FinishBuilds();
    Refresh(World);
    FinishBuilds();
}

bool MTerrain::IsLoading() const
{
    return Terrains.ContainsByPredicate([](const FMade& Made)
    {
        return Made.Build.IsValid();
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
        if (!Made.Terrain.IsValid() || !Made.Heights.IsValid() || !Made.Terrain.HasComponent<FTerrainComponent>())
        {
            continue;
        }

        // Each outline follows the ground, a little above it so the surface does not hide it
        const FTerrainComponent& Terrain = Made.Terrain.GetComponent<FTerrainComponent>();
        const FTransform Space = Made.Terrain.ComputeWorldTransform();
        for (const FAreaCapsule& Area : FAreas::GatherHoles(Made.Terrain))
        {
            const TArray<FVector2> Points = FAreas::GetOutline(Area, AreaLineSpacing);
            TArray<FVector> Outline;
            Outline.Reserve(Points.Num());
            for (const FVector2 Point : Points)
            {
                const float Height =
                    FTerrainChunks::SampleHeight(*Made.Heights, Terrain.Size, Terrain.HeightRange, Point) + AreaLineLift;
                Outline.Add(Space.TransformPosition(FVector(Point.X, Point.Y, Height)));
            }
            FDebugLines::AddLoop(Out, FAreas::Color, Outline, 3.0f);
        }
    }
}

void MTerrain::Refresh(MWorld& World)
{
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
        FMade* Found = Terrains.FindByPredicate([Source](const FMade& Made)
        {
            return Made.Terrain == Source;
        });
        if (Found == nullptr)
        {
            Found = &Terrains.Emplace();
            Found->Terrain = Source;
        }
        FMade& Made = *Found;
        if (Made.Build.IsValid() || !LoadHeights(Made))
        {
            continue;
        }
        UpdateSurface(Made, bReload);
        const FTerrainComponent& Terrain = Source.GetComponent<FTerrainComponent>();
        const uint64 Shape = GetShapeHash(Terrain, *Made.Heights, Made.PixelHash);
        const TArray<FAreaCapsule> HoleAreas = FAreas::GatherHoles(Source);
        const uint64 Inputs = GetInputsHash(Terrain, Shape, Made.Surface, HoleAreas);
        if (Inputs != Made.Inputs)
        {
            Make(Made, Inputs, Shape, HoleAreas);
        }
    }
}

bool MTerrain::LoadHeights(FMade& Made)
{
    const FTerrainComponent& Terrain = Made.Terrain.GetComponent<FTerrainComponent>();
    const TResult<TSharedPtr<const FGrayImage>> Heights = Loader != nullptr
        ? Loader->LoadHeightMap(Terrain.Heights)
        : TResult<TSharedPtr<const FGrayImage>>(MakeError("The terrain has no asset loader."));
    if (Heights.IsError())
    {
        FLog::WarningOnChange(LogTerrain, Made.Problem,
            FString::Format("Terrain '{}' has no heights: {}", Made.Terrain.GetName(), Heights.GetError().Message));
        return false;
    }
    if (Heights.GetValue() != Made.Heights)
    {
        Made.Heights = Heights.GetValue();
        Made.PixelHash = Made.Heights->GetPixelHash(0);
    }
    return true;
}

void MTerrain::UpdateSurface(FMade& Made, bool bReload) const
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

void MTerrain::Make(FMade& Made, uint64 Inputs, uint64 Shape, TArrayView<const FAreaCapsule> HoleAreas)
{
    const MEntity Source = Made.Terrain;
    const FTerrainComponent& Terrain = Source.GetComponent<FTerrainComponent>();
    const FGrayImage& Heights = *Made.Heights;
    Made.Inputs = Inputs;
    const TSharedPtr<const FGrayImage> OldGround = Made.Ground;
    Made.Ground.Reset();
    if (Heights.Width < 2 || Heights.Height < 2 || Heights.Pixels.Num() != Heights.Width * Heights.Height
        || Terrain.HeightRange.Y <= Terrain.HeightRange.X)
    {
        FLog::WarningOnChange(LogTerrain, Made.Problem,
            FString::Format("Terrain '{}' needs a height image of at least 2 by 2 pixels, and a Height Range whose Y "
                            "is above its X.",
                Source.GetName()));
        return;
    }
    Made.Problem.Clear();
    if (Terrain.Layers.Num() > FMeshMaterial::MaxLayers)
    {
        FLog::WarningOnChange(LogTerrain, Made.Problem,
            FString::Format("Terrain '{}' has {} layers; it blends only the first {}.", Source.GetName(),
                Terrain.Layers.Num(), FMeshMaterial::MaxLayers));
    }
    MakeGround(Made, Shape, OldGround, HoleAreas);
    MakeChunks(Made, Shape);
}

void MTerrain::MakeGround(
    FMade& Made, uint64 Shape, const TSharedPtr<const FGrayImage>& OldGround, TArrayView<const FAreaCapsule> HoleAreas)
{
    // The heights, or a copy with holes cut in, read by the collider, chunks and placed objects
    const MEntity Source = Made.Terrain;
    const FTerrainComponent& Terrain = Source.GetComponent<FTerrainComponent>();
    const FGrayImage& Heights = *Made.Heights;
    TArray<uint8> Holes = FTerrainChunks::MakeHoles(Heights, Terrain.Size, HoleAreas);
    FAssetId ColliderMap = Terrain.Heights;
    const FAssetId OldCollider = Made.Collider;
    Made.Collider = FAssetId();
    Made.Ground = Made.Heights;
    if (!Holes.IsEmpty())
    {
        ColliderMap = FAssetId::FromHash(FHash::Bytes(HashCombine(Shape, 0xC011D3), Holes));
        if (ColliderMap != OldCollider)
        {
            FGrayImage Cut(Heights.Width, Heights.Height, Heights.Pixels);
            Cut.Holes = MoveTemp(Holes);
            Loader->AddHeightMap(ColliderMap, MoveTemp(Cut));
        }
        Made.Collider = ColliderMap;
        Loader->Acquire(ColliderMap);
        Made.Ground = ColliderMap == OldCollider && OldGround.IsValid() ? OldGround
                                                                        : Loader->LoadHeightMap(ColliderMap).GetValue();
    }

    // The child that collides as a height field, changed only when it differs
    const MEntity Collision =
        FGeneratedChildren::FindOrMake(Source, ColliderKey, FString::Format("{} Collision", Source.GetName()));
    const FCollider3DComponent* const Had = Collision.FindComponent<FCollider3DComponent>();
    FCollider3DComponent Wanted;
    Wanted.Shape = ECollider3DShape::HeightField;
    Wanted.Size = FVector(Terrain.Size.X, Terrain.Size.Y, 0.0f);
    Wanted.HeightMap = ColliderMap;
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
    Loader->Release(OldCollider);
}

void MTerrain::MakeChunks(FMade& Made, uint64 Shape)
{
    // Names each chunk mesh by its inputs so only changed chunks rebuild
    const FTerrainComponent& Terrain = Made.Terrain.GetComponent<FTerrainComponent>();
    const int32 ChunkQuads = FTerrainChunks::GetChunkQuads(Terrain.ChunkQuads);
    const uint64 MaterialHash = GetSurfaceHash(Made.Surface);
    const int32 Across = FTerrainChunks::GetChunkCount(Made.Heights->Width, ChunkQuads);
    const int32 Down = FTerrainChunks::GetChunkCount(Made.Heights->Height, ChunkQuads);
    TSharedPtr<FBuild> Build = MakeShared<FBuild>();
    TArray<FAssetId> Chunks;
    Chunks.SetNum(Across * Down);
    for (int32 Chunk = 0; Chunk < Across * Down; ++Chunk)
    {
        const TArray<uint8> Holes =
            FTerrainChunks::GetChunkHoles(*Made.Ground, Chunk % Across, Chunk / Across, ChunkQuads);
        Chunks[Chunk] = FAssetId::FromHash(
            HashCombine(FHash::Bytes(HashCombine(Shape, static_cast<uint64>(Chunk)), Holes), MaterialHash));
        if (!Loader->FindMeshData(Chunks[Chunk]).IsValid())
        {
            Build->Chunks.Add(Chunk);
        }
    }
    Hold(Made.Wanted, MoveTemp(Chunks));
    ENGINE_TRACE_COUNTER("Terrain.Chunks", Across * Down);
    if (Build->Chunks.IsEmpty())
    {
        Made.Build.Reset();
        Made.Job = {};
        ShowChunks(Made);
        return;
    }
    Build->ChunkQuads = ChunkQuads;
    Build->ChunksAcross = Across;
    StartBuild(Made, MoveTemp(Build));
}

void MTerrain::StartBuild(FMade& Made, TSharedPtr<FBuild> Build)
{
    // Each chunk is built on its own, on the workers
    const FTerrainComponent& Terrain = Made.Terrain.GetComponent<FTerrainComponent>();
    Build->Heights = Made.Ground;
    Build->Size = Terrain.Size;
    Build->HeightRange = Terrain.HeightRange;
    Build->Material = Made.Surface;
    Build->Meshes.SetNum(Build->Chunks.Num());
    Build->Left.Store(Build->Chunks.Num());
    Build->Started = FTrace::Now();
    const FJobWork Work = [Build](int32 Begin, int32 End, int32)
    {
        for (int32 Index = Begin; Index < End; ++Index)
        {
            ENGINE_TRACE_SCOPE("Terrain.Build");
            const int32 Chunk = Build->Chunks[Index];
            FMeshData& Mesh = Build->Meshes[Index];
            Mesh = FTerrainChunks::Build(*Build->Heights, Build->Size, Build->HeightRange, Chunk % Build->ChunksAcross,
                Chunk / Build->ChunksAcross, Build->ChunkQuads);
            Mesh.Materials[0] = Build->Material;
            if (Build->Left.FetchAdd(-1) == 1)
            {
                Build->Ended = FTrace::Now();
            }
        }
    };
    Made.Build = Build;
    if (Jobs != nullptr)
    {
        Made.Job = Jobs->Start(Build->Chunks.Num(), 1, Work);
    }
    else
    {
        Work(0, Build->Chunks.Num(), 0);
        Made.Job = {};
    }
}

void MTerrain::FinishBuilds()
{
    for (FMade& Made : Terrains)
    {
        if (!Made.Build.IsValid() || (Made.Job.IsValid() && !MJobSystem::IsDone(Made.Job)))
        {
            continue;
        }
        const TSharedPtr<FBuild> Build = MoveTemp(Made.Build);
        Made.Job = {};
        for (int32 Index = 0; Index < Build->Chunks.Num(); ++Index)
        {
            FMeshData& Mesh = Build->Meshes[Index];
            if (Index == 0 && !Mesh.Warnings.IsEmpty())
            {
                FLog::Warning(LogTerrain, "Terrain '{}': {}",
                    Made.Terrain.IsValid() ? Made.Terrain.GetName() : FString(), Mesh.Warnings[0]);
            }
            Loader->AddMeshData(Made.Wanted[Build->Chunks[Index]], MoveTemp(Mesh));
        }
        ENGINE_TRACE_COUNTER("Terrain.BuildMs", static_cast<double>(Build->Ended - Build->Started) / 1.0e6);
        if (Made.Terrain.IsValid())
        {
            ShowChunks(Made);
        }
    }
}

void MTerrain::ShowChunks(FMade& Made)
{
    const MEntity Source = Made.Terrain;
    const FTerrainComponent& Terrain = Source.GetComponent<FTerrainComponent>();
    const FGrayImage& Heights = *Made.Heights;
    const int32 ChunkQuads = FTerrainChunks::GetChunkQuads(Terrain.ChunkQuads);
    const int32 Across = FTerrainChunks::GetChunkCount(Heights.Width, ChunkQuads);
    for (const MEntity Child : Source.GetChildren())
    {
        const FGeneratedComponent* const Generated = Child.FindComponent<FGeneratedComponent>();
        if (Generated != nullptr && Generated->Key != ColliderKey
            && Generated->Key >= static_cast<uint64>(Made.Wanted.Num()))
        {
            Child.Destroy();
        }
    }
    for (int32 Chunk = 0; Chunk < Made.Wanted.Num(); ++Chunk)
    {
        const MEntity Child = FGeneratedChildren::FindOrMake(
            Source, static_cast<uint64>(Chunk), FString::Format("{} Chunk {}", Source.GetName(), Chunk));
        const FVector Origin =
            FTerrainChunks::GetChunkOrigin(Heights, Terrain.Size, Chunk % Across, Chunk / Across, ChunkQuads);
        if (Child.GetComponent<FTransformComponent>().Local.Location != Origin)
        {
            Child.EditComponent<FTransformComponent>().Local.Location = Origin;
        }
        const FStaticMeshComponent* const Mesh = Child.FindComponent<FStaticMeshComponent>();
        if (Mesh == nullptr)
        {
            Child.AddComponent<FStaticMeshComponent>().Mesh = Made.Wanted[Chunk];
        }
        else
        {
            Child.SetIfChanged(&FStaticMeshComponent::Mesh, Made.Wanted[Chunk]);
        }
    }

    Hold(Made.Chunks, Made.Wanted);
}

void MTerrain::Hold(TArray<FAssetId>& Held, TArray<FAssetId> Ids)
{
    // Held first, so an id in both lists is never let go of in between
    for (const FAssetId Id : Ids)
    {
        Loader->Acquire(Id);
    }
    for (const FAssetId Id : Held)
    {
        Loader->Release(Id);
    }
    Held = MoveTemp(Ids);
}

void MTerrain::ReleaseAll(FMade& Made)
{
    if (Loader == nullptr)
    {
        return;
    }
    Hold(Made.Chunks, {});
    Hold(Made.Wanted, {});
    Loader->Release(Made.Collider);
    Made.Collider = FAssetId();
}

uint64 MTerrain::GetShapeHash(const FTerrainComponent& Terrain, const FGrayImage& Heights, uint64 PixelHash)
{
    const TArray<float> Values = {
        Terrain.Size.X,
        Terrain.Size.Y,
        Terrain.HeightRange.X,
        Terrain.HeightRange.Y,
        static_cast<float>(FTerrainChunks::GetChunkQuads(Terrain.ChunkQuads)),
        static_cast<float>(Heights.Width),
        static_cast<float>(Heights.Height),
    };
    return FHash::Floats(PixelHash, Values);
}

uint64 MTerrain::GetInputsHash(const FTerrainComponent& Terrain, uint64 Shape, const FMeshMaterial& Surface,
    TArrayView<const FAreaCapsule> HoleAreas)
{
    // The shape, then the friction, the surface and the hole areas; never 0, which means not made
    TArray<float> Values = {Terrain.Friction};
    for (const FAreaCapsule& Hole : HoleAreas)
    {
        Values.Append(TArray<float>{Hole.Start.X, Hole.Start.Y, Hole.End.X, Hole.End.Y, Hole.Radius});
    }
    return FHash::Floats(HashCombine(Shape, GetSurfaceHash(Surface)), Values) | 1;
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
    };
    uint64 Seed = HashCombine(Surface.LayerWeights.GetTypeHash(), Surface.ColorMap.GetTypeHash());
    for (const FMaterialLayer& Layer : Surface.Layers)
    {
        Seed = HashCombine(HashCombine(Seed, Layer.BaseColor.GetTypeHash()),
            HashCombine(Layer.Normal.GetTypeHash(), Layer.Orm.GetTypeHash()));
        Seed = HashCombine(Seed, FMath::BitCast<uint32>(Layer.Tiling));
    }
    return FHash::Floats(HashCombine(Seed, FMath::BitCast<uint32>(Surface.LineColor)), Values);
}
