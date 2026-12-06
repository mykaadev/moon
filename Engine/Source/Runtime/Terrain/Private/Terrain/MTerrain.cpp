#include "Terrain/MTerrain.h"

#include "Assets/MAssetLoader.h"
#include "Components/Data/Components.h"
#include "Components/MComponentRegistry.h"
#include "Debug/MDebugDraw.h"
#include "Jobs/MJobSystem.h"
#include "Meshes/Library/FMeshes.h"
#include "Physics3D/Components/Physics3DComponents.h"
#include "Profiling/Library/FTrace.h"
#include "Profiling/MTraceScope.h"
#include "Terrain/Components/TerrainComponents.h"
#include "Terrain/Library/FAreas.h"
#include "Terrain/Library/FTerrainChunks.h"
#include "World/MWorld.h"

#include <bit>
#include <cstring>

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
    Types.Register<FScatterComponent>();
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
    : Jobs(InJobs)
    , Loader(InLoader)
{
}

MTerrain::~MTerrain()
{
    for (const FMade& Made : Terrains)
    {
        if (Jobs != nullptr && Made.Job.IsValid())
        {
            Jobs->Wait(Made.Job);
        }
    }
}

void MTerrain::OnStart(MWorld& World)
{
    // Before the first physics step, so the collider is there from the start
    Refresh(World);
    FinishBuilds();
}

void MTerrain::OnUpdate(MWorld&, float)
{
    FinishBuilds();
}

void MTerrain::OnEditUpdate(MWorld& World, float)
{
    // A build shown first lets its terrain be made again in the same frame
    FinishBuilds();
    Refresh(World);
    FinishBuilds();
}

void MTerrain::AddAreaShapes(const MDebugDraw& Debug, TArray<FDebugShape>& Out) const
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
                Out.Add({.Kind = EDebugShape::Line3D, .From = Space.TransformPosition({From.X, From.Y, FromHeight}), .To = Space.TransformPosition({To.X, To.Y, ToHeight}), .Thickness = Thickness, .Color = Color});
            }
        };
        for (const FAreaCapsule& Area : FAreas::Gather(Made.Terrain, EAreaUse::Clear))
        {
            AddOutline(Area, 0.0f, ClearColor, 2.0f);
            if (Area.Falloff > 0.0f)
            {
                AddOutline(Area, Area.Falloff, FalloffColor, 1.0f);
            }
        }
        for (const FAreaCapsule& Area : FAreas::Gather(Made.Terrain, EAreaUse::Hole))
        {
            AddOutline(Area, 0.0f, HoleColor, 3.0f);
        }
    }
}

void MTerrain::Refresh(MWorld& World)
{
    TArray<MEntity> Sources;
    World.Each<FTerrainComponent>([&Sources](MEntity Entity, const FTerrainComponent&)
        {
        if (Entity.IsActive() && Entity.Has<FTransformComponent>())
        {
            Sources.Add(Entity);
        } });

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
            for (const MEntity Child : Made.Terrain.GetChildren())
            {
                if (Child.Has<FGeneratedComponent>())
                {
                    Child.Destroy();
                }
            }
        }
        const TArray<FAssetId> Chunks = MoveTemp(Made.Chunks);
        const FAssetId Collider = Made.Collider;
        Terrains.RemoveAt(Index);
        for (const FAssetId Id : Chunks)
        {
            Release(Id);
        }
        Release(Collider);
    }

    for (const MEntity Source : Sources)
    {
        FMade* Found = nullptr;
        for (FMade& Made : Terrains)
        {
            Found = Made.Terrain == Source ? &Made : Found;
        }
        if (Found == nullptr)
        {
            Found = &Terrains[Terrains.Add({.Terrain = Source})];
        }
        FMade& Made = *Found;
        if (Made.Build.IsValid())
        {
            continue;
        }

        const FTerrainComponent& Terrain = Source.Get<FTerrainComponent>();
        const TResult<TSharedPtr<const FGrayImage>> Heights = Loader != nullptr ? Loader->LoadHeightMap(Terrain.Heights) : TResult<TSharedPtr<const FGrayImage>>(MakeError("The terrain has no asset loader."));
        if (Heights.IsError())
        {
            Report(Made, FString::Format("Terrain '{}' has no heights: {}", Source.GetName(), Heights.GetError().Message));
            continue;
        }
        if (Heights.GetValue() != Made.Heights)
        {
            Made.Heights = Heights.GetValue();
            Made.PixelHash = Hash(0, TArrayView<const uint8>(reinterpret_cast<const uint8*>(Made.Heights->Pixels.GetData()), Made.Heights->Pixels.Num() * static_cast<int32>(sizeof(uint16))));
        }

        // Everything the ground is made from: the heights, the settings and the hole areas under it
        TArray<float> Values{Terrain.Size.X, Terrain.Size.Y, Terrain.HeightRange.X, Terrain.HeightRange.Y, static_cast<float>(GetChunkQuads(Terrain.ChunkQuads)), Terrain.Friction};
        for (const FAreaCapsule& Hole : FAreas::Gather(Source, EAreaUse::Hole))
        {
            Values.Append(TArray<float>{Hole.Start.X, Hole.Start.Y, Hole.End.X, Hole.End.Y, Hole.Radius});
        }
        const uint64 Inputs = Hash(HashCombine(HashCombine(Made.PixelHash, (static_cast<uint64>(Made.Heights->Width) << 32) | static_cast<uint32>(Made.Heights->Height)), GetMaterialHash(Terrain)), Values) | 1;
        if (Inputs != Made.Inputs)
        {
            Make(Made, Inputs);
        }
    }
}

void MTerrain::Make(FMade& Made, uint64 Inputs)
{
    const MEntity Source = Made.Terrain;
    const FTerrainComponent& Terrain = Source.Get<FTerrainComponent>();
    const FGrayImage& Heights = *Made.Heights;
    Made.Inputs = Inputs;
    if (Heights.Width < 2 || Heights.Height < 2 || Heights.Pixels.Num() != Heights.Width * Heights.Height || Terrain.HeightRange.Y <= Terrain.HeightRange.X)
    {
        Report(Made, FString::Format("Terrain '{}' needs a height image of at least 2 by 2 pixels, and a Height Range whose Y is above its X.", Source.GetName()));
        return;
    }
    Made.Problem = FString();
    if (Terrain.Layers.Num() > FMeshMaterial::MaxLayers)
    {
        Report(Made, FString::Format("Terrain '{}' has {} layers; it blends only the first {}.", Source.GetName(), Terrain.Layers.Num(), FMeshMaterial::MaxLayers));
    }
    const int32 ChunkQuads = GetChunkQuads(Terrain.ChunkQuads);
    const uint64 MaterialHash = GetMaterialHash(Terrain);
    const TArray<FAreaCapsule> HoleAreas = FAreas::Gather(Source, EAreaUse::Hole);
    TArray<uint8> Holes = FTerrainChunks::MakeHoles(Heights, Terrain.Size, HoleAreas);
    const TArray<float> ShapeValues{Terrain.Size.X, Terrain.Size.Y, Terrain.HeightRange.X, Terrain.HeightRange.Y, static_cast<float>(ChunkQuads), static_cast<float>(Heights.Width), static_cast<float>(Heights.Height)};
    const uint64 Shape = Hash(Made.PixelHash, ShapeValues);

    // The collider, at once: the heights themselves, or a copy with the holes
    FAssetId ColliderMap = Terrain.Heights;
    const FAssetId OldCollider = Made.Collider;
    Made.Collider = FAssetId();
    if (!Holes.IsEmpty())
    {
        ColliderMap = MakeId(Hash(HashCombine(Shape, 0xC011D3), Holes));
        Loader->AddHeightMap(ColliderMap, FGrayImage{.Width = Heights.Width, .Height = Heights.Height, .Pixels = Heights.Pixels, .Holes = Holes});
        Made.Collider = ColliderMap;
    }
    const MEntity Collision = FindOrMakeChild(Source, ColliderKey, FString::Format("{} Collision", Source.GetName()));
    const FCollider3DComponent* const Had = Collision.Find<FCollider3DComponent>();
    const FCollider3DComponent Wanted{.Shape = ECollider3DShape::HeightField, .Size = {Terrain.Size.X, Terrain.Size.Y, 0.0f}, .HeightMap = ColliderMap, .HeightRange = Terrain.HeightRange, .Friction = Terrain.Friction};
    if (Had == nullptr)
    {
        Collision.Add<FCollider3DComponent>(Wanted);
    }
    else if (Had->HeightMap != Wanted.HeightMap || Had->Size != Wanted.Size || Had->HeightRange != Wanted.HeightRange || Had->Friction != Wanted.Friction || Had->Shape != Wanted.Shape)
    {
        Collision.Edit<FCollider3DComponent>() = Wanted;
    }
    if (OldCollider != Made.Collider)
    {
        Release(OldCollider);
    }

    // Each chunk's mesh is named by what it is made from, its own holes and the material included,
    // so only the chunks a change reaches are built again, a chunk whose shape stays only takes the
    // new material, and a mesh another world built is used as it is
    const int32 Across = FTerrainChunks::GetChunkCount(Heights.Width, ChunkQuads);
    const int32 Down = FTerrainChunks::GetChunkCount(Heights.Height, ChunkQuads);
    const int32 Cells = Heights.Width - 1;
    TSharedPtr<FBuild> Build = MakeShared<FBuild>();
    Made.Wanted.SetNum(Across * Down);
    Made.Shapes.SetNum(Across * Down);
    TArray<uint8> ChunkHoles;
    for (int32 Chunk = 0; Chunk < Across * Down; ++Chunk)
    {
        ChunkHoles.SetNum(0);
        bool bChunkHoled = false;
        if (!Holes.IsEmpty())
        {
            const int32 FirstColumn = (Chunk % Across) * ChunkQuads;
            const int32 FirstRow = (Chunk / Across) * ChunkQuads;
            for (int32 Row = FirstRow; Row < FMath::Min(FirstRow + ChunkQuads, Heights.Height - 1); ++Row)
            {
                for (int32 Column = FirstColumn; Column < FMath::Min(FirstColumn + ChunkQuads, Cells); ++Column)
                {
                    ChunkHoles.Add(Holes[Row * Cells + Column]);
                    bChunkHoled = bChunkHoled || Holes[Row * Cells + Column] != 0;
                }
            }
        }
        if (!bChunkHoled)
        {
            ChunkHoles.SetNum(0);
        }
        Made.Shapes[Chunk] = Hash(HashCombine(Shape, static_cast<uint64>(Chunk)), ChunkHoles);
        Made.Wanted[Chunk] = MakeId(HashCombine(Made.Shapes[Chunk], MaterialHash));
        if (Loader->FindMeshData(Made.Wanted[Chunk]).IsValid())
        {
            continue;
        }
        const bool bSameShape = Made.Chunks.IsValidIndex(Chunk) && Made.ShownShapes.IsValidIndex(Chunk) && Made.ShownShapes[Chunk] == Made.Shapes[Chunk];
        const TSharedPtr<const FMeshData> Shown = bSameShape ? Loader->FindMeshData(Made.Chunks[Chunk]) : TSharedPtr<const FMeshData>();
        if (Shown.IsValid() && !Shown->Materials.IsEmpty())
        {
            FMeshData Copy = *Shown;
            ApplyMaterial(Copy.Materials[0], Terrain);
            Loader->AddMeshData(Made.Wanted[Chunk], MoveTemp(Copy));
            continue;
        }
        Build->Chunks.Add(Chunk);
    }
    ENGINE_TRACE_COUNTER("Terrain.Chunks", Across * Down);
    if (Build->Chunks.IsEmpty())
    {
        Made.Build.Reset();
        Made.Job = {};
        ShowChunks(Made);
        return;
    }

    // The rest are built on the workers, each chunk on its own
    Build->Heights = Made.Heights;
    Build->Holes = MoveTemp(Holes);
    Build->Size = Terrain.Size;
    Build->HeightRange = Terrain.HeightRange;
    Build->ChunkQuads = ChunkQuads;
    Build->ChunksAcross = Across;
    ApplyMaterial(Build->Material, Terrain);
    Build->Meshes.SetNum(Build->Chunks.Num());
    Build->Ended.SetNum(Build->Chunks.Num());
    Build->Started = FTrace::Now();
    const FJobWork Work = [Build](int32 Begin, int32 End, int32)
    {
        for (int32 Index = Begin; Index < End; ++Index)
        {
            ENGINE_TRACE_SCOPE("Terrain.Build");
            const int32 Chunk = Build->Chunks[Index];
            FMeshData& Mesh = Build->Meshes[Index];
            Mesh = FTerrainChunks::Build(*Build->Heights, Build->Holes, Build->Size, Build->HeightRange, Chunk % Build->ChunksAcross, Chunk / Build->ChunksAcross, Build->ChunkQuads);
            Mesh.Materials[0] = Build->Material;
            FMeshes::Finish(Mesh);
            Build->Ended[Index] = FTrace::Now();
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
        Made.Build.Reset();
        Made.Job = {};
        uint64 Ended = Build->Started;
        for (int32 Index = 0; Index < Build->Chunks.Num(); ++Index)
        {
            FMeshData& Mesh = Build->Meshes[Index];
            if (Index == 0 && !Mesh.Warnings.IsEmpty())
            {
                FLog::Warning(LogTerrain, "Terrain '{}': {}", Made.Terrain.IsValid() ? Made.Terrain.GetName() : FString(), Mesh.Warnings[0]);
            }
            Loader->AddMeshData(Made.Wanted[Build->Chunks[Index]], MoveTemp(Mesh));
            Ended = FMath::Max(Ended, Build->Ended[Index]);
        }
        ENGINE_TRACE_COUNTER("Terrain.BuildMs", static_cast<double>(Ended - Build->Started) / 1.0e6);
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
        const MEntity Child = FindOrMakeChild(Source, static_cast<uint64>(Chunk), FString::Format("{} Chunk {}", Source.GetName(), Chunk));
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

    // The meshes shown before that no chunk shows now
    const TArray<FAssetId> Old = MoveTemp(Made.Chunks);
    Made.Chunks = Made.Wanted;
    Made.ShownShapes = Made.Shapes;
    for (const FAssetId Id : Old)
    {
        if (!Made.Chunks.Contains(Id))
        {
            Release(Id);
        }
    }
}

MEntity MTerrain::FindOrMakeChild(MEntity Terrain, uint64 Key, FStringView Name)
{
    for (const MEntity Child : Terrain.GetChildren())
    {
        const FGeneratedComponent* const Generated = Child.Find<FGeneratedComponent>();
        if (Generated != nullptr && Generated->Key == Key)
        {
            return Child;
        }
    }
    const MEntity Child = Terrain.GetWorld()->CreateEntity(Name);
    Child.Add<FGeneratedComponent>({.Key = Key});
    Child.Add<FTransformComponent>();
    Child.SetParent(Terrain);
    return Child;
}

void MTerrain::Release(FAssetId Id)
{
    if (!Id.IsValid() || Loader == nullptr)
    {
        return;
    }
    for (const FMade& Made : Terrains)
    {
        if (Made.Collider == Id || Made.Chunks.Contains(Id) || Made.Wanted.Contains(Id))
        {
            return;
        }
    }
    Loader->Remove(Id);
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

uint64 MTerrain::GetMaterialHash(const FTerrainComponent& Terrain)
{
    uint64 Seed = HashCombine(Terrain.LayerWeights.GetTypeHash(), Terrain.ColorMap.GetTypeHash());
    for (const FMaterialLayer& Layer : Terrain.Layers)
    {
        Seed = HashCombine(HashCombine(Seed, Layer.BaseColor.GetTypeHash()), HashCombine(Layer.Normal.GetTypeHash(), Layer.Orm.GetTypeHash()));
        Seed = HashCombine(Seed, std::bit_cast<uint32>(Layer.Tiling));
    }
    return Seed;
}

uint64 MTerrain::Hash(uint64 Seed, TArrayView<const float> Values)
{
    for (const float Value : Values)
    {
        Seed = HashCombine(Seed, std::bit_cast<uint32>(Value));
    }
    return Seed;
}

uint64 MTerrain::Hash(uint64 Seed, TArrayView<const uint8> Bytes)
{
    // Eight bytes at a time, then the rest one by one
    const int32 Words = Bytes.Num() / 8;
    for (int32 Word = 0; Word < Words; ++Word)
    {
        uint64 Value = 0;
        std::memcpy(&Value, Bytes.GetData() + Word * 8, sizeof(Value));
        Seed = HashCombine(Seed, Value);
    }
    for (int32 Index = Words * 8; Index < Bytes.Num(); ++Index)
    {
        Seed = HashCombine(Seed, Bytes[Index]);
    }
    return HashCombine(Seed, static_cast<uint64>(Bytes.Num()));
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
