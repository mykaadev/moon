#include "Terrain/MScatter.h"

#include "Components/Data/Components.h"
#include "Components/Library/FGeneratedChildren.h"
#include "Components/MComponentRegistry.h"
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

/** The setting that multiplies every scatter's density */
static constexpr FStringView DensityName = "scatter.Density";

void MScatter::RegisterComponents(MComponentRegistry& Types)
{
    Types.Register<FScatterComponent>();
}

void MScatter::RegisterSubsystem(MComponentRegistry& Types)
{
    Types.RegisterSubsystem<MScatter>({
        .Group = ETickGroup::PrePhysics,
        .UsedWith = {&FReflection::GetStruct<FScatterComponent>()},
        .bInEditor = true,
    });
}

void MScatter::RegisterSettings(MSettings& Settings)
{
    const FSettingDesc Desc{
        .Name = FString(DensityName),
        .Description = "Multiplies every scatter's density, such as 5 for five times as many rocks",
    };
    static_cast<void>(Settings.Register<float>(Desc, 1.0f));
}

MScatter::MScatter(TSetting<float> InDensity)
    : Density(InDensity)
{
}

void MScatter::Initialize(MSession& Session)
{
    if (!Density.IsValid())
    {
        Density = Session.Get<MSettings>().Find<float>(DensityName);
    }
}

void MScatter::OnStart(MWorld& World)
{
    // Before the first physics step, so the meshes that collide are there from the start
    Changes = World.WatchChanges<FScatterComponent, FTerrainComponent, FAreaComponent>();
    Refresh(World);
    static_cast<void>(World.TakeChanges(Changes));
}

void MScatter::OnUpdate(MWorld& World, float)
{
    if (!World.TakeChanges(Changes).IsEmpty())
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
    World.Each<FScatterComponent>([&Sources](MEntity Entity, const FScatterComponent&)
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
        {
            return Placed.Scatter == Source;
        });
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
        FLog::WarningOnChange(LogScatter, Placed.Problem,
            FString::Format("Scatter '{}' has no terrain under it, so it places nothing. Move it over a terrain.",
                Source.GetName()));
        if (Placed.Inputs.IsSet())
        {
            FGeneratedChildren::DestroyAll(Source);
            Placed.Inputs.Reset();
            Placed.Ground.Reset();
        }
        return false;
    }
    const MTerrain* const Terrains = World.GetSubsystem<MTerrain>();
    const TSharedPtr<const FGrayImage> Heights =
        Terrains != nullptr ? Terrains->FindGround(Terrain) : TSharedPtr<const FGrayImage>();
    if (!Heights.IsValid())
    {
        FLog::WarningOnChange(LogScatter, Placed.Problem,
            FString::Format("Scatter '{}' has no ground to place on: its terrain '{}' has none made.", Source.GetName(),
                Terrain.GetName()));
        return false;
    }

    // Everything the meshes are placed from, in the terrain's space so that moving both together changes nothing
    const FTerrainComponent& Ground = Terrain.Get<FTerrainComponent>();
    const FScatterComponent& Settings = Source.Get<FScatterComponent>();
    const FTransform Area = Source.ComputeWorldTransform().GetRelativeTo(Terrain.ComputeWorldTransform());
    FInputs Inputs{.Settings = Settings,
        .Area = Area,
        .Clear = FAreas::GatherClear(Terrain),
        .Size = Ground.Size,
        .HeightRange = Ground.HeightRange,
        .Scale = Density.IsValid() ? FMath::Max(Density.Get(), 0.0f) : 1.0f,
        .Ground = Heights.Get()};
    if (Placed.Inputs.IsSet() && *Placed.Inputs == Inputs)
    {
        return false;
    }
    const FInputs& Used = Placed.Inputs.Emplace(MoveTemp(Inputs));
    Placed.Ground = Heights;

    ENGINE_TRACE_SCOPE("Scatter.Place");
    const FScatterPlacement Made =
        FScatterRules::Place(Settings, Area, *Heights, Ground.Size, Ground.HeightRange, Used.Clear, Used.Scale);
    if (Made.bCapped)
    {
        FLog::WarningOnChange(LogScatter, Placed.Problem,
            FString::Format("Scatter '{}' places fewer meshes than its density asks: its area holds too many cells. "
                            "Lower the density or split the area.",
                Source.GetName()));
    }
    else
    {
        Placed.Problem = FString();
    }
    ENGINE_TRACE_COUNTER("Scatter.Capped", Made.bCapped ? 1 : 0);
    OutTouched += Apply(Source, Settings, Area, Made.Points);
    ENGINE_TRACE_COUNTER("Scatter.Candidates", Made.Candidates);
    ENGINE_TRACE_COUNTER("Scatter.Placed", Made.Points.Num());
    if (World.GetKind() != EWorldKind::Edit)
    {
        FLog::Info(
            LogScatter, "'{}' placed {} meshes from {} cells.", Source.GetName(), Made.Points.Num(), Made.Candidates);
    }
    return true;
}

int32 MScatter::Apply(
    MEntity Scatter, const FScatterComponent& Settings, const FTransform& Area, TArrayView<const FScatterPoint> Points)
{
    // The meshes placed before, in the order of their cells' keys
    TArray<MEntity> Shown = FGeneratedChildren::Gather(Scatter);
    Shown.Sort([](const MEntity& Left, const MEntity& Right)
    {
        return Left.Get<FGeneratedComponent>().Key < Right.Get<FGeneratedComponent>().Key;
    });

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
                Mesh.Add<FCollider3DComponent>(MakeCollider(Kind));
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
    bool bChanged = Mesh.SetIfChanged(&FTransformComponent::Local, Local);
    bChanged = Mesh.SetIfChanged(&FStaticMeshComponent::Mesh, Kind.Mesh) || bChanged;
    const FCollider3DComponent* const Collider = Mesh.Find<FCollider3DComponent>();
    if (!Kind.bCollides && Collider != nullptr)
    {
        Mesh.Remove<FCollider3DComponent>();
        bChanged = true;
    }
    else if (Kind.bCollides && Collider == nullptr)
    {
        Mesh.Add<FCollider3DComponent>(MakeCollider(Kind));
        bChanged = true;
    }
    else if (Kind.bCollides && *Collider != MakeCollider(Kind))
    {
        Mesh.Edit<FCollider3DComponent>() = MakeCollider(Kind);
        bChanged = true;
    }
    return bChanged;
}

FCollider3DComponent MScatter::MakeCollider(const FScatterMesh& Kind)
{
    return {.Shape = ECollider3DShape::Mesh, .Friction = Kind.Friction};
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
        const FVector Local = Entity.ComputeWorldTransform().InverseTransformPosition(Place);
        if (FTerrainChunks::IsOnTerrain(Terrain.Size, {Local.X, Local.Y}))
        {
            Found = Entity;
        }
    });
    return Found;
}
