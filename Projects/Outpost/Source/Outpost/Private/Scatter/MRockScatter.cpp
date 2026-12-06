#include "Scatter/MRockScatter.h"

#include "Components/Data/Components.h"
#include "Components/MComponentRegistry.h"
#include "Math/MRandomStream.h"
#include "Physics3D/Components/Physics3DComponents.h"
#include "Physics3D/MPhysics3D.h"
#include "Profiling/MTraceScope.h"
#include "Scatter/Components/ScatterComponents.h"
#include "World/MWorld.h"

#include <cmath>

static constexpr FLogCategory LogScatter{"Scatter"};

void MRockScatter::RegisterModule(MComponentRegistry& Types)
{
    Types.Register<FRockScatterComponent>();
    Types.Register<FScatterKeepOutComponent>();
    Types.RegisterSubsystem<MRockScatter>({
        .Group = ETickGroup::PostPhysics,
        .UsedWith = {&FReflection::GetStruct<FRockScatterComponent>()},
        .bInEditor = true,
        .Create = []()
        {
            return TUniquePtr<MSubsystem>(MakeUnique<MRockScatter>());
        },
    });
}

void MRockScatter::OnFixedUpdate(MWorld& World, float)
{
    // After the first physics step, so the ground's collider is there for the rays
    if (bScattered)
    {
        return;
    }
    bScattered = true;
    const TArray<MEntity> Sources = GatherSources(World);
    ScatterAll(World, Sources, Sources);
}

void MRockScatter::OnEditUpdate(MWorld& World, float)
{
    // The first update lists every entity, so every scatter places its meshes
    if (Changes == IndexNone)
    {
        Changes = World.WatchChanges<FRockScatterComponent, FScatterKeepOutComponent, FTransformComponent, FCollider3DComponent>();
    }

    // A changed scatter places its own meshes again; a changed keep-out area or ground, every scatter's
    TArray<MEntity> Affected;
    bool bAll = false;
    for (const MEntity Entity : World.TakeChanges(Changes))
    {
        // A ground's own generated collider, such as a terrain's, places every scatter again
        const bool bValid = Entity.IsValid();
        if (bValid && Entity.Has<FGeneratedComponent>())
        {
            bAll = bAll || (Entity.Has<FCollider3DComponent>() && KnownLimits.Contains(Entity.GetParent()));
            continue;
        }
        if (KnownLimits.Contains(Entity) || (bValid && Entity.Has<FScatterKeepOutComponent>()))
        {
            bAll = true;
        }
        else if (KnownSources.Contains(Entity) || (bValid && Entity.Has<FRockScatterComponent>()))
        {
            Affected.AddUnique(Entity);
        }
    }
    const TArray<MEntity> Sources = GatherSources(World);
    if (bAll)
    {
        Affected = KnownSources;
        for (const MEntity Source : Sources)
        {
            Affected.AddUnique(Source);
        }
    }
    if (Affected.IsEmpty())
    {
        return;
    }

    // A scatter that went away, or was switched off, only loses its meshes
    TArray<MEntity> Placing;
    for (const MEntity Entity : Affected)
    {
        if (Sources.Contains(Entity))
        {
            Placing.Add(Entity);
        }
        else if (Entity.IsValid())
        {
            ClearGenerated(Entity);
        }
    }
    ScatterAll(World, Sources, Placing);

    // What to watch for next
    KnownSources = Sources;
    KnownLimits.SetNum(0);
    for (const MEntity Source : Sources)
    {
        if (const MEntity Ground = Source.Get<FRockScatterComponent>().Ground.Resolve(World); Ground.IsValid())
        {
            KnownLimits.AddUnique(Ground);
        }
    }
    World.Each<FScatterKeepOutComponent>([this](MEntity Entity, const FScatterKeepOutComponent&)
        { KnownLimits.AddUnique(Entity); });
}

void MRockScatter::ScatterAll(MWorld& World, TArrayView<const MEntity> Sources, TArrayView<const MEntity> Placing) const
{
    ENGINE_TRACE_SCOPE("RockScatter");
    const TArray<FKeepOut> KeepOuts = GatherKeepOuts(World);
    int64 AuthoredTotal = 0;
    for (const MEntity Source : Sources)
    {
        AuthoredTotal += Source.Get<FRockScatterComponent>().Count;
    }
    for (const MEntity Source : Placing)
    {
        // The meshes from before go first
        ClearGenerated(Source);

        // A total count is shared out as the scenes' counts are
        const int32 Authored = Source.Get<FRockScatterComponent>().Count;
        int32 Count = Authored;
        if (TotalCount.IsSet())
        {
            Count = AuthoredTotal > 0 ? static_cast<int32>(static_cast<int64>(TotalCount.GetValue()) * Authored / AuthoredTotal) : 0;
        }
        const int32 Placed = Scatter(World, Source, Count, KeepOuts);
        if (Placed < Count)
        {
            FLog::Warning(LogScatter, "'{}' placed {} of {} meshes: the rest found no free ground. Widen its area, or allow steeper slopes.", Source.GetName(), Placed, Count);
        }
        else
        {
            FLog::Info(LogScatter, "'{}' placed {} meshes.", Source.GetName(), Placed);
        }
    }
}

void MRockScatter::ClearGenerated(MEntity Source)
{
    for (const MEntity Child : Source.GetChildren())
    {
        if (Child.Has<FGeneratedComponent>())
        {
            Child.Destroy();
        }
    }
}

TArray<MRockScatter::FKeepOut> MRockScatter::GatherKeepOuts(MWorld& World)
{
    TArray<FKeepOut> KeepOuts;
    World.Each<FScatterKeepOutComponent>([&KeepOuts](MEntity Entity, const FScatterKeepOutComponent& Area)
        {
        if (!Entity.IsActive() || !Entity.Has<FTransformComponent>())
        {
            return;
        }
        const FTransform Transform = Entity.ComputeWorldTransform();
        const FVector End = Transform.Location + Transform.Rotation.RotateVector(FVector::Forward()) * Area.Length;
        KeepOuts.Add({.Start = {Transform.Location.X, Transform.Location.Y}, .End = {End.X, End.Y}, .Radius = Area.Radius}); });
    return KeepOuts;
}

TArray<MEntity> MRockScatter::GatherSources(MWorld& World)
{
    TArray<MEntity> Sources;
    World.Each<FRockScatterComponent>([&Sources](MEntity Entity, const FRockScatterComponent&)
        {
        if (Entity.IsActive() && Entity.Has<FTransformComponent>())
        {
            Sources.Add(Entity);
        } });
    return Sources;
}

int32 MRockScatter::Scatter(MWorld& World, MEntity Source, int32 Count, TArrayView<const FKeepOut> KeepOuts)
{
    const FRockScatterComponent& Settings = Source.Get<FRockScatterComponent>();
    const MPhysics3D* const Physics = World.GetSubsystem<MPhysics3D>();
    if (Physics == nullptr || Count <= 0 || PickMesh(Settings, 0.0f) == nullptr)
    {
        return 0;
    }
    const MEntity Ground = Settings.Ground.Resolve(World);
    const FTransform SourceTransform = Source.ComputeWorldTransform();
    const float MaxSlopeCosine = FMath::Cos(FMath::DegreesToRadians(Settings.MaxSlope));
    const float DensityPeak = FMath::Max(Settings.SteepDensity, 1.0f);
    const FString Name = FString::Format("{} Mesh", Source.GetName());

    MRandomStream Random(static_cast<uint64>(static_cast<uint32>(Settings.Seed)));
    int32 Placed = 0;
    for (int32 Try = 0; Try < Count * TriesPerMesh && Placed < Count; ++Try)
    {
        // Every try draws the same numbers, so a change to one rule moves few meshes
        const FVector2 Spot{(Random.Fraction() - 0.5f) * Settings.Area.X, (Random.Fraction() - 0.5f) * Settings.Area.Y};
        const float Keep = Random.Fraction();
        const float Choice = Random.Fraction();
        const float Size = Random.Fraction();
        const float Yaw = Random.FloatInRange(0.0f, 2.0f * FMath::Pi);
        const float TiltDirection = Random.FloatInRange(0.0f, 2.0f * FMath::Pi);
        const float Tilt = FMath::DegreesToRadians(Random.FloatInRange(0.0f, Settings.MaxTilt));
        const FVector Shape{Random.FloatInRange(-1.0f, 1.0f), Random.FloatInRange(-1.0f, 1.0f), Random.FloatInRange(-1.0f, 1.0f)};

        const FVector Above = SourceTransform.TransformPosition({Spot.X, Spot.Y, 0.0f});
        if (IsKeptOut({Above.X, Above.Y}, KeepOuts))
        {
            continue;
        }
        const TOptional<FHit3D> Hit = Physics->CastRay(Above + FVector::Up() * RayReach, Above - FVector::Up() * RayReach);
        // A terrain's collider is a generated child of the ground
        if (!Hit.IsSet() || (Ground.IsValid() && Hit->Entity != Ground && Hit->Entity.GetParent() != Ground) || Hit->Normal.Z < MaxSlopeCosine)
        {
            continue;
        }

        // Steeper ground keeps more of its tries, up to SteepDensity times as many as flat ground,
        // and the area's rim fewer, down to none at its edge
        const float Steepness = Settings.MaxSlope > 0.0f ? FMath::Clamp(std::acos(FMath::Clamp(Hit->Normal.Z, -1.0f, 1.0f)) / FMath::DegreesToRadians(Settings.MaxSlope), 0.0f, 1.0f) : 0.0f;
        const float FromCenter = FVector2{Spot.X / FMath::Max(Settings.Area.X * 0.5f, 1.0f), Spot.Y / FMath::Max(Settings.Area.Y * 0.5f, 1.0f)}.Length();
        const float Rim = Settings.EdgeFade > 0.0f ? FMath::Clamp((1.0f - FromCenter) / Settings.EdgeFade, 0.0f, 1.0f) : 1.0f;
        const float Clump = Settings.Clumping > 0.0f ? FMath::Lerp(1.0f, ClumpNoise(Spot, Settings.ClumpSize, Settings.Seed), Settings.Clumping) : 1.0f;
        if (Keep * DensityPeak > FMath::Lerp(1.0f, Settings.SteepDensity, Steepness) * Rim * Clump)
        {
            continue;
        }
        const FScatterMesh* const Kind = PickMesh(Settings, Choice);

        // Sizes spread evenly in steps of doubling, so small and large ones both show
        const float Scale = Kind->MinScale * std::pow(Kind->MaxScale / Kind->MinScale, std::pow(Size, Settings.SizeBias));
        const FVector Scales = FVector{1.0f + Shape.X * Settings.ShapeVariation, 1.0f + Shape.Y * Settings.ShapeVariation, 1.0f + Shape.Z * Settings.ShapeVariation} * Scale;

        // Turned about its own up, leaned at random, then stood on the ground as GroundAlignment says
        const FVector Up = (FVector::Up() * (1.0f - Settings.GroundAlignment) + Hit->Normal * Settings.GroundAlignment).GetSafeNormal();
        const FVector LeanAxis{FMath::Cos(TiltDirection), FMath::Sin(TiltDirection), 0.0f};
        const FQuat Rotation = TurnUpTo(Up) * FQuat::FromAxisAngle(LeanAxis, Tilt) * FQuat::FromAxisAngle(FVector::Up(), Yaw);
        const FTransform Placement{.Location = Hit->Point - Up * (Kind->Sink * Scales.Z), .Rotation = Rotation, .Scale = Scales};

        const MEntity Mesh = World.CreateEntity(Name);
        Mesh.Add<FGeneratedComponent>();
        Mesh.Add<FTransformComponent>().Local = Placement.GetRelativeTo(SourceTransform);
        Mesh.Add<FStaticMeshComponent>().Mesh = Kind->Mesh;
        if (Kind->bCollides)
        {
            Mesh.Add<FCollider3DComponent>({.Shape = ECollider3DShape::Mesh, .Friction = 0.9f});
        }
        Mesh.SetParent(Source);
        ++Placed;
    }
    return Placed;
}

bool MRockScatter::IsKeptOut(FVector2 Point, TArrayView<const FKeepOut> KeepOuts)
{
    for (const FKeepOut& Area : KeepOuts)
    {
        // The nearest point of the strip's middle line
        const FVector2 Along = Area.End - Area.Start;
        const float LengthSquared = FVector2::DotProduct(Along, Along);
        const float Alpha = LengthSquared > 0.0f ? FMath::Clamp(FVector2::DotProduct(Point - Area.Start, Along) / LengthSquared, 0.0f, 1.0f) : 0.0f;
        if (FVector2::DistanceSquared(Point, Area.Start + Along * Alpha) < Area.Radius * Area.Radius)
        {
            return true;
        }
    }
    return false;
}

const FScatterMesh* MRockScatter::PickMesh(const FRockScatterComponent& Settings, float Choice)
{
    float Total = 0.0f;
    for (const FScatterMesh& Kind : Settings.Meshes)
    {
        Total += Kind.Mesh.IsValid() ? Kind.Weight : 0.0f;
    }
    if (Total <= 0.0f)
    {
        return nullptr;
    }
    float Remaining = Choice * Total;
    const FScatterMesh* Last = nullptr;
    for (const FScatterMesh& Kind : Settings.Meshes)
    {
        if (!Kind.Mesh.IsValid() || Kind.Weight <= 0.0f)
        {
            continue;
        }
        Last = &Kind;
        Remaining -= Kind.Weight;
        if (Remaining < 0.0f)
        {
            return &Kind;
        }
    }
    return Last;
}

float MRockScatter::ClumpNoise(FVector2 Point, float Size, int32 Seed)
{
    // Random values on the corners of a grid, blended smoothly between them and squared, so
    // clumps are rarer than the bare ground between them
    const float X = Point.X / Size;
    const float Y = Point.Y / Size;
    const float CellX = FMath::Floor(X);
    const float CellY = FMath::Floor(Y);
    const int32 Left = static_cast<int32>(CellX);
    const int32 Bottom = static_cast<int32>(CellY);
    const float FractionX = X - CellX;
    const float FractionY = Y - CellY;
    const float AlphaX = FractionX * FractionX * (3.0f - 2.0f * FractionX);
    const float AlphaY = FractionY * FractionY * (3.0f - 2.0f * FractionY);
    const float Lower = FMath::Lerp(HashCorner(Left, Bottom, Seed), HashCorner(Left + 1, Bottom, Seed), AlphaX);
    const float Upper = FMath::Lerp(HashCorner(Left, Bottom + 1, Seed), HashCorner(Left + 1, Bottom + 1, Seed), AlphaX);
    const float Value = FMath::Lerp(Lower, Upper, AlphaY);
    return Value * Value;
}

float MRockScatter::HashCorner(int32 X, int32 Y, int32 Seed)
{
    // Mixes the corner's coordinates and the seed until every bit depends on all three
    uint32 Hash = static_cast<uint32>(X) * 0x8DA6B343u ^ static_cast<uint32>(Y) * 0xD8163841u ^ static_cast<uint32>(Seed) * 0xCB1AB31Fu;
    Hash ^= Hash >> 16;
    Hash *= 0x7FEB352Du;
    Hash ^= Hash >> 15;
    Hash *= 0x846CA68Bu;
    Hash ^= Hash >> 16;
    return static_cast<float>(Hash >> 8) / static_cast<float>(1u << 24);
}

FQuat MRockScatter::TurnUpTo(const FVector& Up)
{
    const FVector Axis = FVector::CrossProduct(FVector::Up(), Up);
    const float Sine = Axis.Length();
    if (Sine < 1.0e-5f)
    {
        return FQuat::Identity();
    }
    return FQuat::FromAxisAngle(Axis / Sine, FMath::Atan2(Sine, FVector::DotProduct(FVector::Up(), Up)));
}
