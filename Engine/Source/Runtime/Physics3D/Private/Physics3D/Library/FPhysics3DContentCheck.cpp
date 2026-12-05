#include "Physics3D/Library/FPhysics3DContentCheck.h"

#include "Assets/MAssetLoader.h"
#include "Assets/MAssetRegistry.h"
#include "Components/Data/Components.h"
#include "Physics3D/Library/FBox3D.h"
#include "Physics3D/MPhysics3D.h"
#include "Prefabs/MPrefabLibrary.h"
#include "Scenes/Library/FScene.h"
#include "World/MWorld.h"

#include <cmath>

static constexpr float CheckStepTime = 1.0f / 60.0f;
static constexpr int32 MeshSteps = 60;
static constexpr int32 FieldSteps = 120;
static constexpr float MeshSpacing = 1000.0f;
static constexpr float DropHeight = 100.0f;
static constexpr float BallRadius = 50.0f;

TResult<int32> FPhysics3DContentCheck::CheckFolder(FStringView Path, const MComponentRegistry& Types, MJobSystem* Jobs)
{
    TResult<TUniquePtr<MAssetRegistry>> Assets = MAssetRegistry::Create(Path);
    if (!Assets.IsOk())
    {
        return Assets.GetError();
    }
    MAssetLoader Loader(*Assets.GetValue(), Jobs);

    FString Problems;
    const int32 Checked = CheckMeshes(*Assets.GetValue(), Loader, Jobs, Problems) + CheckHeightFields(*Assets.GetValue(), Types, Loader, Problems);
    if (!Problems.IsEmpty())
    {
        return FError{Problems};
    }
    return Checked;
}

int32 FPhysics3DContentCheck::CheckMeshes(const MAssetRegistry& Assets, MAssetLoader& Loader, MJobSystem* Jobs, FString& Problems)
{
    // Every mesh is read side by side first, so each read below only waits
    TArray<FAssetEntry> Meshes;
    for (FAssetEntry& Entry : Assets.GetEntries())
    {
        if (Entry.Type == EAssetType::Mesh)
        {
            Loader.RequestMeshData(Entry.Id);
            Meshes.Add(MoveTemp(Entry));
        }
    }

    // Each mesh stands in a row, static, with a dynamic copy just above it that falls onto it
    TUniquePtr<MWorld> World = MWorld::Create();
    const MPhysics3D& Physics = World->AddSubsystem<MPhysics3D>(ETickGroup::Physics, Jobs, &Loader);
    TArray<FAssetEntry> Placed;
    TArray<MEntity> Statics;
    TArray<MEntity> Dynamics;
    float Cursor = 0.0f;
    for (const FAssetEntry& Entry : Meshes)
    {
        const TResult<TSharedPtr<const FMeshData>> Data = Loader.LoadMeshData(Entry.Id);
        if (!Data.IsOk())
        {
            Problems += FString::Format("{}: {}\n", Entry.SourcePath, Data.GetError().Message);
            continue;
        }
        const FVector Min = Data.GetValue()->BoundsMin;
        const FVector Max = Data.GetValue()->BoundsMax;
        const FVector Where{Cursor - Min.X, 0.0f, 0.0f};
        Cursor += Max.X - Min.X + MeshSpacing;

        MEntity Static = World->CreateEntity(Entry.SourcePath);
        Static.Add<FTransformComponent>().Local.Location = Where;
        Static.Add<FCollider3DComponent>({.Shape = ECollider3DShape::Mesh, .Mesh = Entry.Id});

        MEntity Dynamic = World->CreateEntity(Entry.SourcePath);
        Dynamic.Add<FTransformComponent>().Local.Location = Where + FVector{0.0f, 0.0f, Max.Z - Min.Z + DropHeight};
        Dynamic.Add<FBody3DComponent>();
        Dynamic.Add<FCollider3DComponent>({.Shape = ECollider3DShape::Mesh, .Mesh = Entry.Id});

        Placed.Add(Entry);
        Statics.Add(Static);
        Dynamics.Add(Dynamic);
    }

    Step(*World, MeshSteps);

    for (int32 Index = 0; Index < Placed.Num(); ++Index)
    {
        const FString& Name = Placed[Index].SourcePath;
        if (Physics.GetShapeCount(Statics[Index]) == 0)
        {
            Problems += FString::Format("{}: makes no shape for a static body.\n", Name);
        }
        if (Physics.GetShapeCount(Dynamics[Index]) == 0)
        {
            Problems += FString::Format("{}: makes no shape for a dynamic body.\n", Name);
        }
        else if (!(Physics.GetMass(Dynamics[Index]) > 0.0f))
        {
            Problems += FString::Format("{}: makes a dynamic body with no mass.\n", Name);
        }
        const FBody3DComponent& Body = Dynamics[Index].Get<FBody3DComponent>();
        if (!IsFinite(Dynamics[Index].Get<FTransformComponent>().Local) || !IsFinite(Body.Velocity) || !IsFinite(Body.AngularVelocity))
        {
            Problems += FString::Format("{}: a dynamic body of it has numbers that are not finite after {} steps.\n", Name, MeshSteps);
        }
    }
    return Placed.Num();
}

int32 FPhysics3DContentCheck::CheckHeightFields(const MAssetRegistry& Assets, const MComponentRegistry& Types, MAssetLoader& Loader, FString& Problems)
{
    // The height maps are found where colliders name them: in each scene, and in each prefab placed on its own
    MPrefabLibrary Prefabs(Assets, Types);
    TArray<FAssetId> Checked;
    for (const FAssetEntry& Entry : Assets.GetEntries())
    {
        if (Entry.Type != EAssetType::Scene && Entry.Type != EAssetType::Prefab)
        {
            continue;
        }
        TUniquePtr<MWorld> World = MWorld::Create();
        if (Entry.Type == EAssetType::Scene)
        {
            const TResult<int32> Loaded = FScene::Load(*World, Types, Entry.SourcePath, &Prefabs);
            if (!Loaded.IsOk())
            {
                Problems += FString::Format("{}: {}\n", Entry.SourcePath, Loaded.GetError().Message);
                continue;
            }
        }
        else
        {
            const TResult<MEntity> Placed = Prefabs.Instantiate(*World, Entry.Id);
            if (!Placed.IsOk())
            {
                Problems += FString::Format("{}: {}\n", Entry.SourcePath, Placed.GetError().Message);
                continue;
            }
        }

        World->Each<FCollider3DComponent>([&](MEntity Entity, const FCollider3DComponent& Collider)
            {
            if (Collider.Shape != ECollider3DShape::HeightField || Checked.Contains(Collider.HeightMap))
            {
                return;
            }
            Checked.Add(Collider.HeightMap);
            CheckHeightField(Collider, Entity.ComputeWorldTransform(), FString::Format("{} ({})", Entry.SourcePath, Entity.GetName()), Loader, Problems); });
    }
    return Checked.Num();
}

void FPhysics3DContentCheck::CheckHeightField(const FCollider3DComponent& Placed, const FTransform& Place, FStringView Name, MAssetLoader& Loader, FString& Problems)
{
    // The field is made as placed; its heights are measured in its frame, with the place's scale in the collider's numbers
    const FCollider3DComponent Collider = FBox3D::GetScaledCollider(Placed, Place.Scale);
    FTransform Frame = Place;
    Frame.Scale = FVector::One();
    const FVector Up = Frame.Rotation.RotateVector(FVector::Up());

    TUniquePtr<MWorld> World = MWorld::Create();
    const MPhysics3D& Physics = World->AddSubsystem<MPhysics3D>(ETickGroup::Physics, nullptr, &Loader);
    MEntity Field = World->CreateEntity("Field");
    Field.Add<FTransformComponent>().Local = Place;
    Field.Add<FCollider3DComponent>(Placed);
    Step(*World, 1);
    if (Physics.GetShapeCount(Field) == 0)
    {
        Problems += FString::Format("{}: the height map makes no field.\n", Name);
        return;
    }

    // The ball starts just above the surface at the field's middle
    const FVector Top = Frame.TransformPosition(Collider.Offset + FVector{0.0f, 0.0f, Collider.HeightRange.Y + DropHeight});
    const FVector Bottom = Frame.TransformPosition(Collider.Offset + FVector{0.0f, 0.0f, Collider.HeightRange.X - DropHeight});
    const TOptional<FHit3D> Surface = Physics.CastRay(Top, Bottom);
    if (!Surface.IsSet())
    {
        Problems += FString::Format("{}: the field has no surface at its middle.\n", Name);
        return;
    }
    MEntity Ball = World->CreateEntity("Ball");
    Ball.Add<FTransformComponent>().Local.Location = Surface->Point + Up * (BallRadius + 10.0f);
    Ball.Add<FBody3DComponent>();
    Ball.Add<FCollider3DComponent>({.Shape = ECollider3DShape::Sphere, .Radius = BallRadius});
    Step(*World, FieldSteps);

    // It lies within the field's heights, and no part of the field is above it
    const FVector Location = Ball.Get<FTransformComponent>().Local.Location;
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
        Problems += FString::Format("{}: a ball dropped on the field's middle falls through it, to {} cm.\n", Name, Height);
    }
}

void FPhysics3DContentCheck::Step(MWorld& World, int32 Steps)
{
    for (int32 Index = 0; Index < Steps; ++Index)
    {
        World.FixedUpdate(CheckStepTime);
    }
}

bool FPhysics3DContentCheck::IsFinite(const FTransform& Transform)
{
    const FQuat& Rotation = Transform.Rotation;
    return IsFinite(Transform.Location) && IsFinite(Transform.Scale) && std::isfinite(Rotation.X) && std::isfinite(Rotation.Y) && std::isfinite(Rotation.Z) && std::isfinite(Rotation.W);
}

bool FPhysics3DContentCheck::IsFinite(const FVector& Vector)
{
    return std::isfinite(Vector.X) && std::isfinite(Vector.Y) && std::isfinite(Vector.Z);
}
