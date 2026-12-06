#include "Terrain/MScatter.h"

#include "Assets/MAssetLoader.h"
#include "Components/Data/Components.h"
#include "Components/MComponentRegistry.h"
#include "Misc/Library/FHash.h"
#include "Physics3D/Components/Physics3DComponents.h"
#include "Profiling/MTraceScope.h"
#include "Settings/MSettings.h"
#include "Terrain/Components/TerrainComponents.h"
#include "Terrain/Library/FAreas.h"
#include "Terrain/Library/FScatterRules.h"
#include "Terrain/Library/FTerrainChunks.h"
#include "Terrain/MTerrain.h"
#include "World/MWorld.h"

static constexpr FLogCategory LogScatter{"Scatter"};

void MScatter::RegisterSubsystem(MComponentRegistry& Types, MAssetLoader* InLoader, MSettings& Settings)
{
    const TSetting<float> Density = Settings.Register<float>({
                                                                 .Name = "scatter.Density",
                                                                 .Description = "Multiplies every scatter's density, such as 5 for five times as many rocks",
                                                             },
        1.0f);
    Types.RegisterSubsystem<MScatter>({
        .Group = ETickGroup::PrePhysics,
        .UsedWith = {&FReflection::GetStruct<FScatterComponent>()},
        .bInEditor = true,
        .Create = [InLoader, Density]()
        {
            return TUniquePtr<MSubsystem>(MakeUnique<MScatter>(InLoader, Density));
        },
    });
}

MScatter::MScatter(MAssetLoader* InLoader, TSetting<float> InDensity)
    : Loader(InLoader)
    , Density(InDensity)
{
}

void MScatter::OnStart(MWorld& World)
{
    // Before the first physics step, so the meshes that collide are there from the start
    Refresh(World);
}

void MScatter::OnEditUpdate(MWorld& World, float)
{
    Refresh(World);
}

void MScatter::Refresh(MWorld& World)
{
    TArray<MEntity> Sources;
    World.Each<FScatterComponent>([&Sources](MEntity Entity, const FScatterComponent&)
        {
        if (Entity.IsActive() && Entity.Has<FTransformComponent>())
        {
            Sources.Add(Entity);
        } });

    // A scatter that went away, or was switched off, loses its meshes
    for (int32 Index = Scatters.Num() - 1; Index >= 0; --Index)
    {
        if (!Sources.Contains(Scatters[Index].Scatter))
        {
            if (Scatters[Index].Scatter.IsValid())
            {
                ClearGenerated(Scatters[Index].Scatter);
            }
            Scatters.RemoveAt(Index);
        }
    }

    int32 TouchedNow = 0;
    bool bPlacedAny = false;
    const float Scale = Density.IsValid() ? FMath::Max(Density.Get(), 0.0f) : 1.0f;
    for (const MEntity Source : Sources)
    {
        FPlaced* Found = nullptr;
        for (FPlaced& Placed : Scatters)
        {
            Found = Placed.Scatter == Source ? &Placed : Found;
        }
        if (Found == nullptr)
        {
            Found = &Scatters[Scatters.Add({.Scatter = Source})];
        }
        FPlaced& Placed = *Found;

        // The ground is the terrain under the scatter's entity
        const MEntity Terrain = FindTerrain(World, Source);
        if (!Terrain.IsValid())
        {
            Report(Placed, FString::Format("Scatter '{}' has no terrain under it, so it places nothing. Move it over a terrain.", Source.GetName()));
            if (Placed.Inputs != 0)
            {
                ClearGenerated(Source);
                Placed.Inputs = 0;
            }
            continue;
        }
        const FTerrainComponent& Ground = Terrain.Get<FTerrainComponent>();
        const TResult<TSharedPtr<const FGrayImage>> Heights = Loader != nullptr ? Loader->LoadHeightMap(Ground.Heights) : TResult<TSharedPtr<const FGrayImage>>(MakeError("The scatter has no asset loader."));
        if (Heights.IsError())
        {
            Report(Placed, FString::Format("Scatter '{}' cannot read its terrain's heights: {}", Source.GetName(), Heights.GetError().Message));
            continue;
        }
        Placed.Problem = FString();

        // Everything the meshes are placed from, in the terrain's space so that moving both together changes nothing
        const FScatterComponent& Settings = Source.Get<FScatterComponent>();
        const FTransform Area = Source.ComputeWorldTransform().GetRelativeTo(Terrain.ComputeWorldTransform());
        const TArray<FAreaCapsule> Clear = FAreas::Gather(Terrain, EAreaUse::Clear);
        const TArray<FAreaCapsule> HoleAreas = FAreas::Gather(Terrain, EAreaUse::Hole);
        TArray<float> Values{Area.Location.X, Area.Location.Y, Area.Location.Z, Area.Rotation.X, Area.Rotation.Y, Area.Rotation.Z, Area.Rotation.W, Area.Scale.X, Area.Scale.Y, Area.Scale.Z,
            Ground.Size.X, Ground.Size.Y, Ground.HeightRange.X, Ground.HeightRange.Y, Scale,
            Settings.Size.X, Settings.Size.Y, Settings.Falloff, Settings.Density, static_cast<float>(Settings.Seed), Settings.SizeBias, Settings.GroundAlignment, Settings.MaxTilt, Settings.ShapeVariation};
        for (const FScatterRule& Rule : Settings.Rules)
        {
            Values.Append(TArray<float>{static_cast<float>(Rule.Kind), Rule.Range.X, Rule.Range.Y, Rule.Factor.X, Rule.Factor.Y, Rule.NoiseSize});
        }
        uint64 Inputs = HashCombine(reinterpret_cast<uintptr_t>(Heights.GetValue().Get()), Settings.Rules.Num());
        for (const FScatterMesh& Mesh : Settings.Meshes)
        {
            Inputs = HashCombine(Inputs, Mesh.Mesh.GetTypeHash());
            Values.Append(TArray<float>{Mesh.Weight, Mesh.MinScale, Mesh.MaxScale, Mesh.Sink, Mesh.bCollides ? 1.0f : 0.0f});
        }
        for (const TArray<FAreaCapsule>* Areas : {&Clear, &HoleAreas})
        {
            Values.Add(static_cast<float>(Areas->Num()));
            for (const FAreaCapsule& Capsule : *Areas)
            {
                Values.Append(TArray<float>{Capsule.Start.X, Capsule.Start.Y, Capsule.End.X, Capsule.End.Y, Capsule.Radius, Capsule.Falloff});
            }
        }
        Inputs = FHash::Floats(Inputs, Values) | 1;
        if (Inputs == Placed.Inputs)
        {
            continue;
        }
        Placed.Inputs = Inputs;

        ENGINE_TRACE_SCOPE("Scatter.Place");
        const FGrayImage& Image = *Heights.GetValue();
        const TArray<uint8> Holes = FTerrainChunks::MakeHoles(Image, Ground.Size, HoleAreas);
        int32 Candidates = 0;
        const TArray<FScatterPoint> Points = FScatterRules::Place(Settings, Area, Image, Holes, Ground.Size, Ground.HeightRange, Clear, Scale, Candidates);
        TouchedNow += Apply(Source, Settings, Area, Points);
        bPlacedAny = true;
        ENGINE_TRACE_COUNTER("Scatter.Candidates", Candidates);
        ENGINE_TRACE_COUNTER("Scatter.Placed", Points.Num());
        if (World.GetKind() != EWorldKind::Edit)
        {
            FLog::Info(LogScatter, "'{}' placed {} meshes from {} cells.", Source.GetName(), Points.Num(), Candidates);
        }
    }
    if (bPlacedAny)
    {
        Touched = TouchedNow;
        ENGINE_TRACE_COUNTER("Scatter.Touched", Touched);
    }
}

int32 MScatter::Apply(MEntity Scatter, const FScatterComponent& Settings, const FTransform& Area, TArrayView<const FScatterPoint> Points)
{
    // The meshes placed before, in the order of their cells' keys
    TArray<MEntity> Shown;
    for (const MEntity Child : Scatter.GetChildren())
    {
        if (Child.Has<FGeneratedComponent>())
        {
            Shown.Add(Child);
        }
    }
    Shown.Sort([](const MEntity& Left, const MEntity& Right)
        { return Left.Get<FGeneratedComponent>().Key < Right.Get<FGeneratedComponent>().Key; });

    // Walks both lists in key order: a cell only before is destroyed, one only now is made, and one in both changes only what differs
    int32 Changed = 0;
    const FString Name = FString::Format("{} Mesh", Scatter.GetName());
    int32 Old = 0;
    int32 New = 0;
    while (Old < Shown.Num() || New < Points.Num())
    {
        const uint64 OldKey = Old < Shown.Num() ? Shown[Old].Get<FGeneratedComponent>().Key : 0;
        if (New == Points.Num() || (Old < Shown.Num() && OldKey < Points[New].Key))
        {
            Shown[Old++].Destroy();
            ++Changed;
            continue;
        }
        const FScatterPoint& Point = Points[New++];
        const FScatterMesh& Kind = Settings.Meshes[Point.Mesh];
        const FTransform Local = Point.Transform.GetRelativeTo(Area);
        if (Old == Shown.Num() || Point.Key < OldKey)
        {
            const MEntity Mesh = Scatter.GetWorld()->CreateEntity(Name);
            Mesh.Add<FGeneratedComponent>({.Key = Point.Key});
            Mesh.Add<FTransformComponent>().Local = Local;
            Mesh.Add<FStaticMeshComponent>().Mesh = Kind.Mesh;
            if (Kind.bCollides)
            {
                Mesh.Add<FCollider3DComponent>({.Shape = ECollider3DShape::Mesh, .Friction = 0.9f});
            }
            Mesh.SetParent(Scatter);
            ++Changed;
            continue;
        }
        const MEntity Mesh = Shown[Old++];
        bool bChanged = false;
        if (Mesh.Get<FTransformComponent>().Local != Local)
        {
            Mesh.Edit<FTransformComponent>().Local = Local;
            bChanged = true;
        }
        if (Mesh.Get<FStaticMeshComponent>().Mesh != Kind.Mesh)
        {
            Mesh.Edit<FStaticMeshComponent>().Mesh = Kind.Mesh;
            bChanged = true;
        }
        if (Mesh.Has<FCollider3DComponent>() != Kind.bCollides)
        {
            if (Kind.bCollides)
            {
                Mesh.Add<FCollider3DComponent>({.Shape = ECollider3DShape::Mesh, .Friction = 0.9f});
            }
            else
            {
                Mesh.Remove<FCollider3DComponent>();
            }
            bChanged = true;
        }
        Changed += bChanged ? 1 : 0;
    }
    return Changed;
}

MEntity MScatter::FindTerrain(MWorld& World, MEntity Scatter)
{
    const FVector Place = Scatter.ComputeWorldTransform().Location;
    MEntity Found;
    World.Each<FTerrainComponent>([&Found, &Place](MEntity Entity, const FTerrainComponent& Terrain)
        {
        if (Found.IsValid() || !Entity.IsActive() || !Entity.Has<FTransformComponent>())
        {
            return;
        }
        const FVector Local = FTransform{.Location = Place, .Rotation = FQuat::Identity(), .Scale = FVector::One()}.GetRelativeTo(Entity.ComputeWorldTransform()).Location;
        if (FMath::Abs(Local.X) <= Terrain.Size.X * 0.5f && FMath::Abs(Local.Y) <= Terrain.Size.Y * 0.5f)
        {
            Found = Entity;
        } });
    return Found;
}

void MScatter::ClearGenerated(MEntity Scatter)
{
    for (const MEntity Child : Scatter.GetChildren())
    {
        if (Child.Has<FGeneratedComponent>())
        {
            Child.Destroy();
        }
    }
}

void MScatter::Report(FPlaced& Placed, FString Problem)
{
    if (Placed.Problem != Problem)
    {
        FLog::Warning(LogScatter, "{}", Problem);
        Placed.Problem = MoveTemp(Problem);
    }
}
