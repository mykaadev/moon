#include "Terrain/MScatter.h"

#include "Components/Data/Components.h"
#include "Components/Library/FGeneratedChildren.h"
#include "Components/MComponentRegistry.h"
#include "Misc/Library/FHash.h"
#include "Physics3D/Components/Physics3DComponents.h"
#include "Profiling/MTraceScope.h"
#include "Settings/MSettings.h"
#include "Terrain/Components/TerrainComponents.h"
#include "Terrain/Library/FAreas.h"
#include "Terrain/Library/FScatterRules.h"
#include "Terrain/MTerrain.h"
#include "World/MWorld.h"

static constexpr FLogCategory LogScatter{"Scatter"};

void MScatter::RegisterComponents(MComponentRegistry& Types)
{
    Types.Register<FScatterComponent>();
}

void MScatter::RegisterSubsystem(MComponentRegistry& Types, MSettings& Settings)
{
    const FSettingDesc Desc{
        .Name = "scatter.Density",
        .Description = "Multiplies every scatter's density, such as 5 for five times as many rocks",
    };
    const TSetting<float> Density = Settings.Register<float>(Desc, 1.0f);
    Types.RegisterSubsystem<MScatter>({
        .Group = ETickGroup::PrePhysics,
        .UsedWith = {&FReflection::GetStruct<FScatterComponent>()},
        .bInEditor = true,
        .Create = [Density]()
        {
            return TUniquePtr<MSubsystem>(MakeUnique<MScatter>(Density));
        },
    });
}

MScatter::MScatter(TSetting<float> InDensity)
    : Density(InDensity)
{
}

void MScatter::OnStart(MWorld& World)
{
    // Before the first physics step, so the meshes that collide are there from the start
    Watched = World.WatchChanges<FScatterComponent, FTerrainComponent, FAreaComponent>();
    Refresh(World);
    static_cast<void>(World.TakeChanges(Watched));
}

void MScatter::OnUpdate(MWorld& World, float)
{
    if (!World.TakeChanges(Watched).IsEmpty())
    {
        Refresh(World);
    }
}

void MScatter::OnEditUpdate(MWorld& World, float)
{
    Refresh(World);
}

void MScatter::Refresh(MWorld& World)
{
    TArray<MEntity> Sources;
    World.Each<FScatterComponent>(
        [&Sources](MEntity Entity, const FScatterComponent&)
        {
            if (Entity.IsActive() && Entity.Has<FTransformComponent>())
            {
                Sources.Add(Entity);
            }
        });

    // A scatter that went away, or was switched off, loses its meshes
    for (int32 Index = Scatters.Num() - 1; Index >= 0; --Index)
    {
        if (!Sources.Contains(Scatters[Index].Scatter))
        {
            if (Scatters[Index].Scatter.IsValid())
            {
                FGeneratedChildren::DestroyAll(Scatters[Index].Scatter);
            }
            Scatters.RemoveAt(Index);
        }
    }

    [[maybe_unused]] int32 Touched = 0;
    bool bPlacedAny = false;
    for (const MEntity Source : Sources)
    {
        FPlaced* Found = Scatters.FindByPredicate([Source](const FPlaced& Placed)
            { return Placed.Scatter == Source; });
        if (Found == nullptr)
        {
            Found = &Scatters[Scatters.Add({.Scatter = Source})];
        }
        bPlacedAny = Place(World, *Found, Touched) || bPlacedAny;
    }
    if (bPlacedAny)
    {
        ENGINE_TRACE_COUNTER("Scatter.Touched", Touched);
    }
}

bool MScatter::Place(MWorld& World, FPlaced& Placed, int32& OutTouched)
{
    // The ground is the terrain under the scatter's entity
    const MEntity Source = Placed.Scatter;
    const MEntity Terrain = FindTerrain(World, Source);
    if (!Terrain.IsValid())
    {
        Report(Placed, FString::Format("Scatter '{}' has no terrain under it, so it places nothing. Move it over a terrain.", Source.GetName()));
        if (Placed.Inputs != 0)
        {
            FGeneratedChildren::DestroyAll(Source);
            Placed.Inputs = 0;
            Placed.Ground.Reset();
        }
        return false;
    }
    const MTerrain* const Terrains = World.GetSubsystem<MTerrain>();
    const TSharedPtr<const FGrayImage> Heights = Terrains != nullptr ? Terrains->FindGround(Terrain) : TSharedPtr<const FGrayImage>();
    if (!Heights.IsValid())
    {
        Report(Placed, FString::Format("Scatter '{}' has no ground to place on: its terrain '{}' has none made.", Source.GetName(), Terrain.GetName()));
        return false;
    }

    // Everything the meshes are placed from, in the terrain's space so that moving both together changes nothing
    const FTerrainComponent& Ground = Terrain.Get<FTerrainComponent>();
    const FScatterComponent& Settings = Source.Get<FScatterComponent>();
    const FTransform Area = Source.ComputeWorldTransform().GetRelativeTo(Terrain.ComputeWorldTransform());
    const TArray<FAreaCapsule> Clear = FAreas::GatherClear(Terrain);
    const float Scale = Density.IsValid() ? FMath::Max(Density.Get(), 0.0f) : 1.0f;
    const uint64 Inputs = GetInputsHash(Settings, Ground, Area, *Heights, Scale, Clear);
    if (Inputs == Placed.Inputs)
    {
        return false;
    }
    Placed.Inputs = Inputs;
    Placed.Ground = Heights;

    ENGINE_TRACE_SCOPE("Scatter.Place");
    int32 Candidates = 0;
    bool bCapped = false;
    const TArray<FScatterPoint> Points = FScatterRules::Place(Settings, Area, *Heights, Ground.Size, Ground.HeightRange, Clear, Scale, Candidates, bCapped);
    if (bCapped)
    {
        Report(Placed, FString::Format("Scatter '{}' places fewer meshes than its density asks: its area holds too many cells. Lower the density or split the area.", Source.GetName()));
    }
    else
    {
        Placed.Problem = FString();
    }
    ENGINE_TRACE_COUNTER("Scatter.Capped", bCapped ? 1 : 0);
    OutTouched += Apply(Source, Settings, Area, Points);
    ENGINE_TRACE_COUNTER("Scatter.Candidates", Candidates);
    ENGINE_TRACE_COUNTER("Scatter.Placed", Points.Num());
    if (World.GetKind() != EWorldKind::Edit)
    {
        FLog::Info(LogScatter, "'{}' placed {} meshes from {} cells.", Source.GetName(), Points.Num(), Candidates);
    }
    return true;
}

uint64 MScatter::GetInputsHash(const FScatterComponent& Settings, const FTerrainComponent& Ground, const FTransform& Area,
    const FGrayImage& Heights, float Scale, TArrayView<const FAreaCapsule> Clear)
{
    TArray<float> Values{
        Area.Location.X,
        Area.Location.Y,
        Area.Location.Z,
        Area.Rotation.X,
        Area.Rotation.Y,
        Area.Rotation.Z,
        Area.Rotation.W,
        Area.Scale.X,
        Area.Scale.Y,
        Area.Scale.Z,
        Ground.Size.X,
        Ground.Size.Y,
        Ground.HeightRange.X,
        Ground.HeightRange.Y,
        Scale,
        Settings.Size.X,
        Settings.Size.Y,
        Settings.Falloff,
        Settings.Density,
        static_cast<float>(Settings.Seed),
        Settings.SizeBias,
        Settings.GroundAlignment,
        Settings.MaxTilt,
        Settings.ShapeVariation,
    };
    for (const FScatterRule& Rule : Settings.Rules)
    {
        Values.Append(TArray<float>{static_cast<float>(Rule.Kind), Rule.Range.X, Rule.Range.Y, Rule.Factor.X, Rule.Factor.Y, Rule.NoiseSize});
    }

    // The ground image by its address: the terrain makes a new one whenever its heights or holes change
    uint64 Inputs = HashCombine(reinterpret_cast<uintptr_t>(&Heights), Settings.Rules.Num());
    for (const FScatterMesh& Mesh : Settings.Meshes)
    {
        Inputs = HashCombine(Inputs, Mesh.Mesh.GetTypeHash());
        Values.Append(TArray<float>{Mesh.Weight, Mesh.MinScale, Mesh.MaxScale, Mesh.Sink, Mesh.bCollides ? 1.0f : 0.0f});
    }
    for (const FAreaCapsule& Capsule : Clear)
    {
        Values.Append(TArray<float>{Capsule.Start.X, Capsule.Start.Y, Capsule.End.X, Capsule.End.Y, Capsule.Radius, Capsule.Falloff});
    }
    return FHash::Floats(Inputs, Values) | 1;
}

int32 MScatter::Apply(MEntity Scatter, const FScatterComponent& Settings, const FTransform& Area, TArrayView<const FScatterPoint> Points)
{
    // The meshes placed before, in the order of their cells' keys
    TArray<MEntity> Shown = FGeneratedChildren::Gather(Scatter);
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
            const MEntity Mesh = FGeneratedChildren::Make(Scatter, Point.Key, Name);
            Mesh.Edit<FTransformComponent>().Local = Local;
            Mesh.Add<FStaticMeshComponent>().Mesh = Kind.Mesh;
            if (Kind.bCollides)
            {
                Mesh.Add<FCollider3DComponent>(MakeCollider());
            }
            ++Changed;
            continue;
        }
        Changed += UpdateMesh(Shown[Old++], Kind, Local) ? 1 : 0;
    }
    return Changed;
}

bool MScatter::UpdateMesh(MEntity Mesh, const FScatterMesh& Kind, const FTransform& Local)
{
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
            Mesh.Add<FCollider3DComponent>(MakeCollider());
        }
        else
        {
            Mesh.Remove<FCollider3DComponent>();
        }
        bChanged = true;
    }
    return bChanged;
}

FCollider3DComponent MScatter::MakeCollider()
{
    return {.Shape = ECollider3DShape::Mesh, .Friction = 0.9f};
}

MEntity MScatter::FindTerrain(MWorld& World, MEntity Scatter)
{
    const FVector Place = Scatter.ComputeWorldTransform().Location;
    MEntity Found;
    World.Each<FTerrainComponent>(
        [&Found, &Place](MEntity Entity, const FTerrainComponent& Terrain)
        {
            if (Found.IsValid() || !Entity.IsActive() || !Entity.Has<FTransformComponent>())
            {
                return;
            }
            const FVector Local = FTransform{.Location = Place, .Rotation = FQuat::Identity(), .Scale = FVector::One()}.GetRelativeTo(Entity.ComputeWorldTransform()).Location;
            if (FMath::Abs(Local.X) <= Terrain.Size.X * 0.5f && FMath::Abs(Local.Y) <= Terrain.Size.Y * 0.5f)
            {
                Found = Entity;
            }
        });
    return Found;
}

void MScatter::Report(FPlaced& Placed, FString Problem)
{
    if (Placed.Problem != Problem)
    {
        FLog::Warning(LogScatter, "{}", Problem);
        Placed.Problem = MoveTemp(Problem);
    }
}
