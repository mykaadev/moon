#include "Authoring/ContentChecks/Libraries/LPhysics3DContentCheckLibrary.h"

#include "Assets/Objects/MAssetLoader.h"
#include "Assets/Registries/MAssetRegistry.h"
#include "Assets/Registries/MAssetTypeRegistry.h"
#include "Assets/Types/FAssetsAssetTypes.h"
#include "Core/Jobs/Objects/MJobSystem.h"
#include "Physics3D/Components/CBody3DComponent.h"
#include "Physics3D/Components/CCollider3DComponent.h"
#include "Physics3D/Subsystems/SPhysics3DSubsystem.h"
#include "Physics3D/Types/FBody3DEvents.h"
#include "World/Components/CTransformComponent.h"
#include "World/Objects/MSession.h"
#include "World/Objects/MWorld.h"
#include "World/Prefabs/Subsystems/SPrefabLibrarySubsystem.h"
#include "World/Registries/MComponentRegistry.h"
#include "World/Scenes/Libraries/LSceneLibrary.h"
#include "World/Types/FWorldAssetTypes.h"

static constexpr float CheckStepTime = 1.0f / 60.0f;
static constexpr int32 MeshSteps = 20;
static constexpr int32 FieldSteps = 30;
static constexpr float MeshSpacing = 1000.0f;
static constexpr float DropHeight = 10.0f;
static constexpr float BallRadius = 50.0f;
static constexpr float MeshBallRadius = 10.0f;

// Meshes thinner than this, in centimeters, are flat cards and can only be static
static constexpr float FlatThickness = 0.01f;

TResult<int32> LPhysics3DContentCheckLibrary::CheckFolder(
    FStringView Path, const MAssetTypeRegistry& AssetTypes, const MComponentRegistry& Types, MJobSystem* Jobs)
{
    TResult<TUniquePtr<MAssetRegistry>> Assets = MAssetRegistry::Create(Path, AssetTypes);
    ENGINE_RETURN_IF_ERROR(Assets);
    MAssetLoader Loader(*Assets.GetValue(), Jobs);

    FString Problems;
    const int32 Checked = CheckMeshes(*Assets.GetValue(), Loader, Jobs, Problems)
        + CheckHeightFields(*Assets.GetValue(), Types, Loader, Problems);
    if (!Problems.IsEmpty())
    {
        return FError(Problems);
    }
    return Checked;
}

int32 LPhysics3DContentCheckLibrary::CheckMeshes(
    const MAssetRegistry& Assets, MAssetLoader& Loader, MJobSystem* Jobs, FString& Problems)
{
    // Every mesh is read side by side first, so each read below only waits
    TArray<FAssetEntry> Meshes;
    for (FAssetEntry& Entry : Assets.GetEntries())
    {
        if (Entry.Type == FAssetsAssetTypes::Mesh)
        {
            Loader.RequestMeshData(Entry.Id);
            Meshes.Add(MoveTemp(Entry));
        }
    }

    // Each mesh stands in a row, static, with a dynamic copy beside it that falls freely
    MSession Session;
    Session.Seed(Loader);
    if (Jobs != nullptr)
    {
        Session.Seed(*Jobs);
    }
    TUniquePtr<MWorld> World = MWorld::Create(nullptr, EWorldType::Game, &Session);
    const SPhysics3DSubsystem& Physics = World->AddSubsystem<SPhysics3DSubsystem>(ETickGroup::Physics);
    TArray<FMeshCheck> Checks;
    float Cursor = 0.0f;
    for (const FAssetEntry& Entry : Meshes)
    {
        const TResult<TSharedPtr<const FMeshData>> Data = Loader.LoadMeshData(Entry.Id);
        if (!Data.IsOk())
        {
            Problems += FString::Format("{}: {}\n", Entry.File, Data.GetError().Message);
            continue;
        }
        Checks.Add(PlaceMesh(*World, Entry.File, Entry.Id, *Data.GetValue(), Cursor));
    }
    DropBalls(*World, Physics, Checks);
    for (const FMeshCheck& Check : Checks)
    {
        ReportMeshCheck(Physics, Check, Problems);
    }
    return Checks.Num();
}

LPhysics3DContentCheckLibrary::FMeshCheck LPhysics3DContentCheckLibrary::PlaceMesh(
    MWorld& World, const FString& Name, FAssetId Id, const FMeshData& Mesh, float& InOutCursor)
{
    const FVector Min = Mesh.BoundsMin;
    const FVector Max = Mesh.BoundsMax;
    const FVector Where = FVector(InOutCursor - Min.X, 0.0f, 0.0f);
    InOutCursor += Max.X - Min.X + MeshSpacing;

    CCollider3DComponent Collider;
    Collider.Shape = ECollider3DShape::Mesh;
    Collider.Mesh = Id;
    FEntity Static = World.CreateEntity(Name);
    Static.AddComponent<CTransformComponent>().Local.Location = Where;
    Static.AddComponent(Collider);

    FEntity Dynamic;
    const FVector Size = Max - Min;
    if (LMathLibrary::Min(Size.X, LMathLibrary::Min(Size.Y, Size.Z)) > FlatThickness)
    {
        Dynamic = World.CreateEntity(Name);
        Dynamic.AddComponent<CTransformComponent>().Local.Location = Where + FVector(0.0f, Size.Y + MeshSpacing, 0.0f);
        Dynamic.AddComponent<CBody3DComponent>();
        Dynamic.AddComponent(Collider);
    }
    const FVector Middle = FVector((Min.X + Max.X) * 0.5f, (Min.Y + Max.Y) * 0.5f, 0.0f);
    FMeshCheck Check;
    Check.Name = Name;
    Check.Static = Static;
    Check.Dynamic = Dynamic;
    Check.Top = Where + Middle + FVector(0.0f, 0.0f, Max.Z);
    Check.Bottom = Where + Middle + FVector(0.0f, 0.0f, Min.Z);
    return Check;
}

CCollider3DComponent LPhysics3DContentCheckLibrary::MakeBall(float Radius)
{
    CCollider3DComponent Ball;
    Ball.Shape = ECollider3DShape::Sphere;
    Ball.Radius = Radius;
    return Ball;
}

void LPhysics3DContentCheckLibrary::DropBalls(MWorld& World, const SPhysics3DSubsystem& Physics, TArray<FMeshCheck>& Checks)
{
    // After the shapes exist, a ball drops where a ray down the middle meets the body
    World.FixedUpdate(CheckStepTime);
    for (FMeshCheck& Check : Checks)
    {
        const TOptional<FHit3D> Surface =
            Physics.CastRay(Check.Top + FVector::Up() * DropHeight, Check.Bottom - FVector::Up() * DropHeight);
        if (Surface.IsSet() && Surface->Entity == Check.Static)
        {
            Check.Ball = World.CreateEntity("Ball");
            Check.Ball.AddComponent<CTransformComponent>().Local.Location =
                Surface->Point + FVector::Up() * (MeshBallRadius + DropHeight);
            Check.Ball.AddComponent<CBody3DComponent>();
            Check.Ball.AddComponent(MakeBall(MeshBallRadius));
            Check.Ball.AddComponent<FBody3DEvents>();
        }
    }

    // A ball may roll off after landing, so a touch at any step counts
    for (int32 Index = 0; Index < MeshSteps; ++Index)
    {
        World.FixedUpdate(CheckStepTime);
        for (FMeshCheck& Check : Checks)
        {
            Check.bTouched = Check.bTouched || (Check.Ball.IsValid() && Physics.IsTouching(Check.Ball, Check.Static));
        }
    }
}

void LPhysics3DContentCheckLibrary::ReportMeshCheck(const SPhysics3DSubsystem& Physics, const FMeshCheck& Check, FString& Problems)
{
    if (Physics.GetShapeCount(Check.Static) == 0)
    {
        Problems += FString::Format("{}: makes no shape for a static body.\n", Check.Name);
    }
    if (Check.Dynamic.IsValid() && Physics.GetShapeCount(Check.Dynamic) == 0)
    {
        Problems += FString::Format("{}: makes no shape for a dynamic body.\n", Check.Name);
    }
    else if (Check.Dynamic.IsValid() && !(Physics.GetMass(Check.Dynamic) > 0.0f))
    {
        Problems += FString::Format("{}: makes a dynamic body with no mass.\n", Check.Name);
    }
    if (Check.Ball.IsValid() && !Check.bTouched)
    {
        Problems += FString::Format(
            "{}: a ball dropped on a static body of it never touches it, so it falls through.\n", Check.Name);
    }
    if (Check.Dynamic.IsValid())
    {
        const CBody3DComponent& Body = Check.Dynamic.GetComponent<CBody3DComponent>();
        if (!IsFinite(Check.Dynamic.GetComponent<CTransformComponent>().Local) || !IsFinite(Body.Velocity)
            || !IsFinite(Body.AngularVelocity))
        {
            Problems += FString::Format(
                "{}: a dynamic body of it has numbers that are not finite after {} steps.\n", Check.Name, MeshSteps);
        }
    }
}

int32 LPhysics3DContentCheckLibrary::CheckHeightFields(
    const MAssetRegistry& Assets, const MComponentRegistry& Types, MAssetLoader& Loader, FString& Problems)
{
    // The height maps are found where colliders name them
    MSession Session;
    Session.Seed(Assets);
    Session.Seed(Types);
    SPrefabLibrarySubsystem& Prefabs = Session.AddSubsystem<SPrefabLibrarySubsystem>(EFramePhase::BeforeRender);
    Session.Start();
    TArray<FAssetId> Checked;
    for (const FAssetEntry& Entry : Assets.GetEntries())
    {
        if (Entry.Type != FWorldAssetTypes::Scene && Entry.Type != FWorldAssetTypes::Prefab)
        {
            continue;
        }
        TUniquePtr<MWorld> World = MWorld::Create();
        if (Entry.Type == FWorldAssetTypes::Scene)
        {
            const TResult<int32> Loaded = LSceneLibrary::Load(*World, Types, LSceneLibrary::GetEntitiesDirectory(Assets, Entry), &Prefabs);
            if (!Loaded.IsOk())
            {
                Problems += FString::Format("{}: {}\n", Entry.File, Loaded.GetError().Message);
                continue;
            }
        }
        else
        {
            const TResult<FEntity> Placed = Prefabs.Instantiate(*World, Entry.Id);
            if (!Placed.IsOk())
            {
                Problems += FString::Format("{}: {}\n", Entry.File, Placed.GetError().Message);
                continue;
            }
        }

        World->Each<CCollider3DComponent>([&](FEntity Entity, const CCollider3DComponent& Collider)
        {
            if (Collider.Shape != ECollider3DShape::HeightField || Checked.Contains(Collider.HeightMap))
            {
                return;
            }
            Checked.Add(Collider.HeightMap);
            CheckHeightField(Collider, Entity.ComputeWorldTransform(),
                FString::Format("{} ({})", Entry.File, Entity.GetName()), Loader, Problems);
        });
    }
    return Checked.Num();
}

void LPhysics3DContentCheckLibrary::CheckHeightField(const CCollider3DComponent& Placed, const FTransform& Place,
    FStringView Name, MAssetLoader& Loader, FString& Problems)
{
    // The field is made as placed; its heights are measured in its frame
    const CCollider3DComponent Collider = SPhysics3DSubsystem::GetScaledCollider(Placed, Place.Scale);
    FTransform Frame = Place;
    Frame.Scale = FVector::One();
    const FVector Up = Frame.Rotation.RotateVector(FVector::Up());

    MSession Session;
    Session.Seed(Loader);
    TUniquePtr<MWorld> World = MWorld::Create(nullptr, EWorldType::Game, &Session);
    const SPhysics3DSubsystem& Physics = World->AddSubsystem<SPhysics3DSubsystem>(ETickGroup::Physics);
    FEntity Field = World->CreateEntity("Field");
    Field.AddComponent<CTransformComponent>().Local = Place;
    Field.AddComponent<CCollider3DComponent>(Placed);
    Step(*World, 1);
    if (Physics.GetShapeCount(Field) == 0)
    {
        Problems += FString::Format("{}: the height map makes no field.\n", Name);
        return;
    }

    // The ball starts just above the surface at the field's middle
    const FVector Top =
        Frame.TransformPosition(Collider.Offset + FVector(0.0f, 0.0f, Collider.HeightRange.Y + DropHeight));
    const FVector Bottom =
        Frame.TransformPosition(Collider.Offset + FVector(0.0f, 0.0f, Collider.HeightRange.X - DropHeight));
    const TOptional<FHit3D> Surface = Physics.CastRay(Top, Bottom);
    if (!Surface.IsSet())
    {
        Problems += FString::Format("{}: the field has no surface at its middle.\n", Name);
        return;
    }
    FEntity Ball = World->CreateEntity("Ball");
    Ball.AddComponent<CTransformComponent>().Local.Location = Surface->Point + Up * (BallRadius + 10.0f);
    Ball.AddComponent<CBody3DComponent>();
    Ball.AddComponent(MakeBall(BallRadius));
    Step(*World, FieldSteps);

    // It lies within the field's heights, and no part of the field is above it
    const FVector Location = Ball.GetComponent<CTransformComponent>().Local.Location;
    if (!IsFinite(Location))
    {
        Problems += FString::Format("{}: a ball dropped on the field has a place that is not finite.\n", Name);
        return;
    }
    const float Height = Frame.Rotation.Inverse().RotateVector(Location - Frame.Location).Z - Collider.Offset.Z;
    const bool bInRange = Height >= Collider.HeightRange.X && Height <= Collider.HeightRange.Y + BallRadius * 2.0f;
    const FVector Above = Location + Up * (Collider.HeightRange.Y - Height + DropHeight);
    if (!bInRange || Physics.CastRay(Above, Location, Ball).IsSet())
    {
        Problems +=
            FString::Format("{}: a ball dropped on the field's middle falls through it, to {} cm.\n", Name, Height);
    }
}

void LPhysics3DContentCheckLibrary::Step(MWorld& World, int32 Steps)
{
    for (int32 Index = 0; Index < Steps; ++Index)
    {
        World.FixedUpdate(CheckStepTime);
    }
}

bool LPhysics3DContentCheckLibrary::IsFinite(const FTransform& Transform)
{
    const FQuat& Rotation = Transform.Rotation;
    return IsFinite(Transform.Location) && IsFinite(Transform.Scale) && LMathLibrary::IsFinite(Rotation.X)
        && LMathLibrary::IsFinite(Rotation.Y) && LMathLibrary::IsFinite(Rotation.Z) && LMathLibrary::IsFinite(Rotation.W);
}

bool LPhysics3DContentCheckLibrary::IsFinite(const FVector& Vector)
{
    return LMathLibrary::IsFinite(Vector.X) && LMathLibrary::IsFinite(Vector.Y) && LMathLibrary::IsFinite(Vector.Z);
}
