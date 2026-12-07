#include "Terrain/MTerrain.h"

#include "Assets/MAssetLoader.h"
#include "Components/Data/Components.h"
#include "Components/Library/FGeneratedChildren.h"
#include "Components/MComponentRegistry.h"
#include "Debug/MDebugDraw.h"
#include "Jobs/MJobSystem.h"
#include "Misc/Library/FHash.h"
#include "Physics3D/Components/Physics3DComponents.h"
#include "Profiling/Library/FTrace.h"
#include "Profiling/MTraceScope.h"
#include "Terrain/Components/TerrainComponents.h"
#include "Terrain/Library/FAreas.h"
#include "Terrain/Library/FTerrainChunks.h"
#include "World/MWorld.h"

static constexpr FLogCategory LogTerrain{"Terrain"};

/** The colors of the areas overlay: a Clear area's edge, where its falloff ends, and a hole's edge */
static constexpr FColor ClearColor = FColor::FromHex(0xE6B061);
static constexpr FColor FalloffColor = FColor::FromHex(0x8A7047);
static constexpr FColor HoleColor = FColor::FromHex(0xEE5A5A);

/** How far apart the areas overlay's outline points are, and how far above the ground they float, in centimeters */
static constexpr float AreaLineSpacing = 150.0f;
static constexpr float AreaLineLift = 25.0f;

void MTerrain::RegisterComponents(MComponentRegistry& Types)
{
    Types.Register<FTerrainComponent>();
    Types.Register<FAreaComponent>();
}

void MTerrain::RegisterSubsystem(MComponentRegistry& Types, MJobSystem* InJobs, MAssetLoader* InLoader, MDebugDraw* InDebug)
{
    if (InDebug != nullptr)
    {
        InDebug->AddCategory({
            .Name = FString(AreasCategory),
            .Label = "Areas",
            .Group = "Terrain",
            .Color = ClearColor,
            .Legend = {{.Color = ClearColor, .Label = "Clear"}, {.Color = FalloffColor, .Label = "Clear falloff"}, {.Color = HoleColor, .Label = "Hole"}},
        });
    }
    Types.RegisterSubsystem<MTerrain>({
        .Group = ETickGroup::PrePhysics,
        .UsedWith = {&FReflection::GetStruct<FTerrainComponent>()},
        .bInEditor = true,
        .Create = [InJobs, InLoader]()
        {
            return TUniquePtr<MSubsystem>(MakeUnique<MTerrain>(InJobs, InLoader));
        },
    });
}

MTerrain::MTerrain(MJobSystem* InJobs, MAssetLoader* InLoader)
    : Jobs(InJobs), Loader(InLoader)
{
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
    Watched = World.WatchChanges<FTerrainComponent, FAreaComponent>();
    Refresh(World);
    FinishBuilds();
    static_cast<void>(World.TakeChanges(Watched));
}

void MTerrain::OnUpdate(MWorld& World, float)
{
    FinishBuilds();
    if (!World.TakeChanges(Watched).IsEmpty())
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

void MTerrain::AddDebugShapes(const MDebugDraw& Debug, TArray<FDebugShape>& Out) const
{
    if (!Debug.IsShown(AreasCategory))
    {
        return;
    }
    for (const FMade& Made : Terrains)
    {
        if (!Made.Terrain.IsValid() || !Made.Heights.IsValid() || !Made.Terrain.Has<FTerrainComponent>())
        {
            continue;
        }

        // Each outline follows the ground, a little above it so the surface does not hide it
        const FTerrainComponent& Terrain = Made.Terrain.Get<FTerrainComponent>();
        const FTransform Space = Made.Terrain.ComputeWorldTransform();
        const auto AddOutline = [&Out, &Made, &Terrain, &Space](const FAreaCapsule& Area, float Grow, FColor Color, float Thickness)
        {
            const TArray<FVector2> Points = FAreas::GetOutline(Area, Grow, AreaLineSpacing);
            for (int32 Index = 0; Index < Points.Num(); ++Index)
            {
                const FVector2 From = Points[Index];
                const FVector2 To = Points[(Index + 1) % Points.Num()];
                const float FromHeight = FTerrainChunks::SampleHeight(*Made.Heights, Terrain.Size, Terrain.HeightRange, From) + AreaLineLift;
                const float ToHeight = FTerrainChunks::SampleHeight(*Made.Heights, Terrain.Size, Terrain.HeightRange, To) + AreaLineLift;
                Out.Add({
                    .Kind = EDebugShape::Line3D,
                    .From = Space.TransformPosition({From.X, From.Y, FromHeight}),
                    .To = Space.TransformPosition({To.X, To.Y, ToHeight}),
                    .Thickness = Thickness,
                    .Color = Color,
                });
            }
        };
        for (const FAreaCapsule& Area : FAreas::GatherClear(Made.Terrain))
        {
            // A Clear area that reaches no part of this terrain is left to the terrains it does reach
            if (!FAreas::Reaches(Area, Terrain.Size))
            {
                continue;
            }
            AddOutline(Area, 0.0f, ClearColor, 2.0f);
            if (Area.Falloff > 0.0f)
            {
                AddOutline(Area, Area.Falloff, FalloffColor, 1.0f);
            }
        }
        for (const FAreaCapsule& Area : FAreas::GatherHoles(Made.Terrain))
        {
            AddOutline(Area, 0.0f, HoleColor, 3.0f);
        }
    }
}

TSharedPtr<const FGrayImage> MTerrain::FindGround(MEntity Terrain) const
{
    const FMade* const Made = Terrains.FindByPredicate([Terrain](const FMade& Each)
        { return Each.Terrain == Terrain; });
    return Made != nullptr ? Made->Ground : TSharedPtr<const FGrayImage>();
}

void MTerrain::Refresh(MWorld& World)
{
    TArray<MEntity> Sources;
    World.Each<FTerrainComponent>(
        [&Sources](MEntity Entity, const FTerrainComponent&)
        {
            if (Entity.IsActive() && Entity.Has<FTransformComponent>())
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
    for (const MEntity Source : Sources)
    {
        FMade* Found = Terrains.FindByPredicate([Source](const FMade& Made)
            { return Made.Terrain == Source; });
        if (Found == nullptr)
        {
            Found = &Terrains[Terrains.Add({.Terrain = Source})];
        }
        FMade& Made = *Found;
        if (Made.Build.IsValid() || !LoadHeights(Made))
        {
            continue;
        }
        const FTerrainComponent& Terrain = Source.Get<FTerrainComponent>();
        const uint64 Shape = GetShapeHash(Terrain, *Made.Heights, Made.PixelHash);
        const TArray<FAreaCapsule> HoleAreas = FAreas::GatherHoles(Source);
        const uint64 Inputs = GetInputsHash(Terrain, Shape, HoleAreas);
        if (Inputs != Made.Inputs)
        {
            Make(Made, Inputs, Shape, HoleAreas);
        }
    }
}

bool MTerrain::LoadHeights(FMade& Made)
{
    const FTerrainComponent& Terrain = Made.Terrain.Get<FTerrainComponent>();
    const TResult<TSharedPtr<const FGrayImage>> Heights = Loader != nullptr
        ? Loader->LoadHeightMap(Terrain.Heights)
        : TResult<TSharedPtr<const FGrayImage>>(MakeError("The terrain has no asset loader."));
    if (Heights.IsError())
    {
        Report(Made, FString::Format("Terrain '{}' has no heights: {}", Made.Terrain.GetName(), Heights.GetError().Message));
        return false;
    }
    if (Heights.GetValue() != Made.Heights)
    {
        Made.Heights = Heights.GetValue();
        const TArrayView<const uint8> Bytes(reinterpret_cast<const uint8*>(Made.Heights->Pixels.GetData()),
            Made.Heights->Pixels.Num() * static_cast<int32>(sizeof(uint16)));
        Made.PixelHash = FHash::Bytes(0, Bytes);
    }
    return true;
}

void MTerrain::Make(FMade& Made, uint64 Inputs, uint64 Shape, TArrayView<const FAreaCapsule> HoleAreas)
{
    const MEntity Source = Made.Terrain;
    const FTerrainComponent& Terrain = Source.Get<FTerrainComponent>();
    const FGrayImage& Heights = *Made.Heights;
    Made.Inputs = Inputs;
    const TSharedPtr<const FGrayImage> OldGround = Made.Ground;
    Made.Ground.Reset();
    if (Heights.Width < 2 || Heights.Height < 2 || Heights.Pixels.Num() != Heights.Width * Heights.Height
        || Terrain.HeightRange.Y <= Terrain.HeightRange.X)
    {
        Report(Made, FString::Format("Terrain '{}' needs a height image of at least 2 by 2 pixels, and a Height Range whose Y is above its X.", Source.GetName()));
        return;
    }
    Made.Problem = FString();
    if (Terrain.Layers.Num() > FMeshMaterial::MaxLayers)
    {
        Report(Made, FString::Format("Terrain '{}' has {} layers; it blends only the first {}.", Source.GetName(), Terrain.Layers.Num(), FMeshMaterial::MaxLayers));
    }
    MakeGround(Made, Shape, OldGround, HoleAreas);
    MakeChunks(Made, Shape);
}

void MTerrain::MakeGround(FMade& Made, uint64 Shape, const TSharedPtr<const FGrayImage>& OldGround, TArrayView<const FAreaCapsule> HoleAreas)
{
    // The heights themselves, or a copy with the holes cut in, which the collider, the chunks and
    // anything placed on the terrain all read
    const MEntity Source = Made.Terrain;
    const FTerrainComponent& Terrain = Source.Get<FTerrainComponent>();
    const FGrayImage& Heights = *Made.Heights;
    TArray<uint8> Holes = FTerrainChunks::MakeHoles(Heights, Terrain.Size, HoleAreas);
    FAssetId ColliderMap = Terrain.Heights;
    const FAssetId OldCollider = Made.Collider;
    Made.Collider = FAssetId();
    Made.Ground = Made.Heights;
    if (!Holes.IsEmpty())
    {
        ColliderMap = MakeId(FHash::Bytes(HashCombine(Shape, 0xC011D3), Holes));
        if (ColliderMap != OldCollider)
        {
            Loader->AddHeightMap(ColliderMap, FGrayImage{.Width = Heights.Width, .Height = Heights.Height, .Pixels = Heights.Pixels, .Holes = MoveTemp(Holes)});
        }
        Made.Collider = ColliderMap;
        Loader->Acquire(ColliderMap);
        Made.Ground = ColliderMap == OldCollider && OldGround.IsValid() ? OldGround : Loader->LoadHeightMap(ColliderMap).GetValue();
    }

    // The child that collides as a height field, changed only when it differs
    const MEntity Collision = FGeneratedChildren::FindOrMake(Source, ColliderKey, FString::Format("{} Collision", Source.GetName()));
    const FCollider3DComponent* const Had = Collision.Find<FCollider3DComponent>();
    const FCollider3DComponent Wanted{
        .Shape = ECollider3DShape::HeightField,
        .Size = {Terrain.Size.X, Terrain.Size.Y, 0.0f},
        .HeightMap = ColliderMap,
        .HeightRange = Terrain.HeightRange,
        .Friction = Terrain.Friction,
    };
    if (Had == nullptr)
    {
        Collision.Add<FCollider3DComponent>(Wanted);
    }
    else if (Had->HeightMap != Wanted.HeightMap || Had->Size != Wanted.Size || Had->HeightRange != Wanted.HeightRange
        || Had->Friction != Wanted.Friction || Had->Shape != Wanted.Shape)
    {
        Collision.Edit<FCollider3DComponent>() = Wanted;
    }
    Loader->Release(OldCollider);
}

void MTerrain::MakeChunks(FMade& Made, uint64 Shape)
{
    // Each chunk's mesh is named by what it is made from, its own holes and the material included,
    // so only the chunks a change reaches are built again, and a mesh another world built is used
    // as it is
    const FTerrainComponent& Terrain = Made.Terrain.Get<FTerrainComponent>();
    const int32 ChunkQuads = GetChunkQuads(Terrain.ChunkQuads);
    const uint64 MaterialHash = GetMaterialHash(Terrain);
    const int32 Across = FTerrainChunks::GetChunkCount(Made.Heights->Width, ChunkQuads);
    const int32 Down = FTerrainChunks::GetChunkCount(Made.Heights->Height, ChunkQuads);
    TSharedPtr<FBuild> Build = MakeShared<FBuild>();
    TArray<FAssetId> Chunks;
    Chunks.SetNum(Across * Down);
    for (int32 Chunk = 0; Chunk < Across * Down; ++Chunk)
    {
        const TArray<uint8> Holes = FTerrainChunks::GetChunkHoles(*Made.Ground, Chunk % Across, Chunk / Across, ChunkQuads);
        Chunks[Chunk] = MakeId(HashCombine(FHash::Bytes(HashCombine(Shape, static_cast<uint64>(Chunk)), Holes), MaterialHash));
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
    const FTerrainComponent& Terrain = Made.Terrain.Get<FTerrainComponent>();
    Build->Heights = Made.Ground;
    Build->Size = Terrain.Size;
    Build->HeightRange = Terrain.HeightRange;
    ApplyMaterial(Build->Material, Terrain);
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
                FLog::Warning(LogTerrain, "Terrain '{}': {}", Made.Terrain.IsValid() ? Made.Terrain.GetName() : FString(), Mesh.Warnings[0]);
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
    const FTerrainComponent& Terrain = Source.Get<FTerrainComponent>();
    const FGrayImage& Heights = *Made.Heights;
    const int32 ChunkQuads = GetChunkQuads(Terrain.ChunkQuads);
    const int32 Across = FTerrainChunks::GetChunkCount(Heights.Width, ChunkQuads);
    for (const MEntity Child : Source.GetChildren())
    {
        const FGeneratedComponent* const Generated = Child.Find<FGeneratedComponent>();
        if (Generated != nullptr && Generated->Key != ColliderKey && Generated->Key >= static_cast<uint64>(Made.Wanted.Num()))
        {
            Child.Destroy();
        }
    }
    for (int32 Chunk = 0; Chunk < Made.Wanted.Num(); ++Chunk)
    {
        const MEntity Child = FGeneratedChildren::FindOrMake(Source, static_cast<uint64>(Chunk), FString::Format("{} Chunk {}", Source.GetName(), Chunk));
        const FVector Origin = FTerrainChunks::GetChunkOrigin(Heights, Terrain.Size, Chunk % Across, Chunk / Across, ChunkQuads);
        if (Child.Get<FTransformComponent>().Local.Location != Origin)
        {
            Child.Edit<FTransformComponent>().Local.Location = Origin;
        }
        const FStaticMeshComponent* const Mesh = Child.Find<FStaticMeshComponent>();
        if (Mesh == nullptr)
        {
            Child.Add<FStaticMeshComponent>().Mesh = Made.Wanted[Chunk];
        }
        else if (Mesh->Mesh != Made.Wanted[Chunk])
        {
            Child.Edit<FStaticMeshComponent>().Mesh = Made.Wanted[Chunk];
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

void MTerrain::Report(FMade& Made, FString Problem)
{
    if (Made.Problem != Problem)
    {
        FLog::Warning(LogTerrain, "{}", Problem);
        Made.Problem = MoveTemp(Problem);
    }
}

void MTerrain::ApplyMaterial(FMeshMaterial& Material, const FTerrainComponent& Terrain)
{
    // With layers, their images give the roughness and metalness, so the material's own stay at 1
    const bool bLayered = !Terrain.Layers.IsEmpty();
    Material.Layers.SetNum(0);
    for (int32 Index = 0; Index < FMath::Min(Terrain.Layers.Num(), FMeshMaterial::MaxLayers); ++Index)
    {
        Material.Layers.Add(Terrain.Layers[Index]);
    }
    Material.LayerWeights = Terrain.LayerWeights;
    Material.ColorMap = Terrain.ColorMap;
    Material.Roughness = bLayered ? 1.0f : FMeshMaterial().Roughness;
    Material.Metallic = bLayered ? 1.0f : 0.0f;
}

uint64 MTerrain::GetShapeHash(const FTerrainComponent& Terrain, const FGrayImage& Heights, uint64 PixelHash)
{
    const TArray<float> Values{
        Terrain.Size.X,
        Terrain.Size.Y,
        Terrain.HeightRange.X,
        Terrain.HeightRange.Y,
        static_cast<float>(GetChunkQuads(Terrain.ChunkQuads)),
        static_cast<float>(Heights.Width),
        static_cast<float>(Heights.Height),
    };
    return FHash::Floats(PixelHash, Values);
}

uint64 MTerrain::GetInputsHash(const FTerrainComponent& Terrain, uint64 Shape, TArrayView<const FAreaCapsule> HoleAreas)
{
    // The shape, then the friction, the material and the hole areas; never 0, which means not made
    TArray<float> Values{Terrain.Friction};
    for (const FAreaCapsule& Hole : HoleAreas)
    {
        Values.Append(TArray<float>{Hole.Start.X, Hole.Start.Y, Hole.End.X, Hole.End.Y, Hole.Radius});
    }
    return FHash::Floats(HashCombine(Shape, GetMaterialHash(Terrain)), Values) | 1;
}

uint64 MTerrain::GetMaterialHash(const FTerrainComponent& Terrain)
{
    uint64 Seed = HashCombine(Terrain.LayerWeights.GetTypeHash(), Terrain.ColorMap.GetTypeHash());
    for (const FMaterialLayer& Layer : Terrain.Layers)
    {
        Seed = HashCombine(HashCombine(Seed, Layer.BaseColor.GetTypeHash()), HashCombine(Layer.Normal.GetTypeHash(), Layer.Orm.GetTypeHash()));
        Seed = HashCombine(Seed, FMath::BitCast<uint32>(Layer.Tiling));
    }
    return Seed;
}

FAssetId MTerrain::MakeId(uint64 Hash)
{
    const uint64 Second = HashCombine(Hash, 0x7E44A1);
    FAssetId Id;
    Id.Guid.A = static_cast<uint32>(Hash >> 32);
    Id.Guid.B = static_cast<uint32>(Hash);
    Id.Guid.C = static_cast<uint32>(Second >> 32);
    Id.Guid.D = static_cast<uint32>(Second) | 1;
    return Id;
}

int32 MTerrain::GetChunkQuads(int32 ChunkQuads)
{
    int32 Quads = 4;
    while (Quads * 2 <= ChunkQuads && Quads < 256)
    {
        Quads *= 2;
    }
    return Quads;
}
