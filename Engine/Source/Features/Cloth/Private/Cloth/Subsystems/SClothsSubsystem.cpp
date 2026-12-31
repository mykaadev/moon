#include "Cloth/Subsystems/SClothsSubsystem.h"

#include "Assets/Meshes/Types/FMeshPose.h"
#include "Assets/Objects/MAssetLoader.h"
#include "Atmosphere/Libraries/LWindsLibrary.h"
#include "Cloth/Libraries/LClothShapesLibrary.h"
#include "Cloth/Libraries/LClothStepsLibrary.h"
#include "Cloth/Types/FClothState.h"
#include "Core/Jobs/Objects/MJobSystem.h"
#include "Rendering/Types/RenderingTypes.h"
#include "World/Clips/Components/CPoseComponent.h"
#include "World/Components/CSpriteComponent.h"
#include "World/Components/CStaticMeshComponent.h"
#include "World/Components/CTransformComponent.h"
#include "World/Objects/MSession.h"
#include "World/Objects/MWorld.h"
#include "World/Registries/MComponentRegistry.h"
#include "World/Scenes/Libraries/LSceneLibrary.h"
#include "World/Solids/Objects/MWorldSolids.h"
#include "World/Sprites/Components/CSpritePoseComponent.h"
#include "World/Sprites/Subsystems/SSpriteSheetsSubsystem.h"
#include "World/Sprites/Types/FSpritePose.h"
#include "World/Types/FScenePlane.h"

static constexpr FLogCategory LogCloth = FLogCategory("Cloth");

// How far around a cloth colliders count as close, in centimeters: more than it moves in a step
static constexpr float CloseBy = 30.0f;

// The transform of an entity without its scale, which the shape of a cloth has already
static FTransform GetPlace(const FTransform& Transform)
{
    FTransform Place = Transform;
    Place.Scale = FVector::One();
    return Place;
}

// The same for a picture, which only turns on Plane
static FTransform GetPlace(const FTransform& Transform, const FScenePlane& Plane)
{
    FTransform Place;
    Place.Location = Transform.Location;
    Place.Rotation = Plane.FromPlaneAngle(Plane.ToPlaneAngle(Transform.Rotation));
    return Place;
}

// The size of the picture of Sprite in World and where it is from its entity, whose scale is Scale
static FSpriteShape FindShape(MWorld& World, const CSpriteComponent& Sprite, const FVector& Scale)
{
    SSpriteSheetsSubsystem* const Sheets = World.FindSubsystem<SSpriteSheetsSubsystem>();
    return Sheets != nullptr ? Sheets->FindShape(Sprite, Scale) : SSpriteSheetsSubsystem::MakeShape(Sprite, Scale, nullptr, 1.0f);
}

SClothsSubsystem::SClothsSubsystem() = default;

SClothsSubsystem::~SClothsSubsystem() = default;

void SClothsSubsystem::RegisterSubsystem(MComponentRegistry& Types)
{
    FSubsystemType Type;
    Type.Group = ETickGroup::Late;
    Type.bLast = true;
    Type.UsedWith = {&LReflectionLibrary::GetStruct<CClothComponent>()};
    Types.RegisterSubsystem<SClothsSubsystem>(MoveTemp(Type));
}

void SClothsSubsystem::Initialize(MSession& Session)
{
    Loader = Session.FindSubsystem<MAssetLoader>();
    Jobs = Session.FindSubsystem<MJobSystem>();
}

void SClothsSubsystem::OnFixedUpdate(MWorld& World, float FixedDeltaTime)
{
    ENGINE_TRACE_SCOPE("Cloth.Move");
    FindCloths(World);
    const TOptional<FRenderWind> Wind = Cloths.IsEmpty() ? TOptional<FRenderWind>() : LWindsLibrary::Find(World);
    const FVector Gravity = LSceneLibrary::GetGravity(World);
    TArray<FClothState*> Moving;
    for (const TUniquePtr<FClothState>& Cloth : Cloths)
    {
        Cloth->Gravity = Gravity;
        if (Prepare(World, Wind, *Cloth))
        {
            Moving.Add(Cloth.Get());
        }
    }
    ENGINE_TRACE_COUNTER("Cloth.Moving", Moving.Num());
    MJobSystem::RunEach(Jobs, Moving.Num(), 1, [&Moving, FixedDeltaTime](int32 Index) { LClothStepsLibrary::Step(*Moving[Index], FixedDeltaTime); });
}

void SClothsSubsystem::OnUpdate(MWorld& World, float)
{
    ENGINE_TRACE_SCOPE("Cloth.Show");
    TArray<FClothState*> Shown;
    for (const TUniquePtr<FClothState>& Cloth : Cloths)
    {
        if (Cloth->Entity.IsValid() && !Cloth->Points.IsEmpty() && !Cloth->bShown)
        {
            Shown.Add(Cloth.Get());
        }
    }
    TArray<TSharedPtr<const FMeshPose>> Poses;
    TArray<TSharedPtr<const FSpritePose>> Pictures;
    Poses.SetNum(Shown.Num());
    Pictures.SetNum(Shown.Num());
    const float Blend = World.GetDrawnBlend();
    const FScenePlane Plane = FScenePlane::Of(World);
    MJobSystem::RunEach(Jobs, Shown.Num(), 1, [&Shown, &Poses, &Pictures, &Plane, Blend](int32 Index)
    {
        // Between the last two steps, as the entity itself is drawn
        FClothState& Cloth = *Shown[Index];
        const CTransformComponent& Transform = Cloth.Entity.GetComponent<CTransformComponent>();
        const float Share = Cloth.bRests ? 1.0f : Blend;
        TArray<FVector> Points = Cloth.Points;
        Cloth.Reach = 0.0f;
        for (int32 Point = 0; Point < Points.Num(); ++Point)
        {
            Points[Point] = Cloth.Before[Point] + (Points[Point] - Cloth.Before[Point]) * Share;
            Cloth.Reach = LMathLibrary::Max(Cloth.Reach, (Points[Point] - Cloth.Place.Location).Length());
        }
        if (!Cloth.Mesh.IsValid())
        {
            Pictures[Index] = LClothShapesLibrary::MakePose(Cloth.Shape, Points, Cloth.Columns, Plane);
            return;
        }
        const TSharedPtr<FMeshPose> Pose = MakeShared<FMeshPose>();
        Pose->Mesh = Cloth.Mesh;
        Pose->Corners = LClothShapesLibrary::MakeCorners(
            Cloth.Shape, Points, Transform.bMoved && !Cloth.bRests ? FTransform::Blend(Transform.PreviousWorld, Transform.World, Blend) : Transform.World);
        Pose->BoundsMin = Pose->Corners[0].Position;
        Pose->BoundsMax = Pose->Corners[0].Position;
        for (const FPosedCorner& Corner : Pose->Corners)
        {
            Pose->BoundsMin = FVector::Min(Pose->BoundsMin, Corner.Position);
            Pose->BoundsMax = FVector::Max(Pose->BoundsMax, Corner.Position);
        }
        Poses[Index] = Pose;
    });
    for (int32 Index = 0; Index < Shown.Num(); ++Index)
    {
        Shown[Index]->bShown = Shown[Index]->bRests;
        if (Pictures[Index].IsValid())
        {
            Shown[Index]->Entity.FindOrAddComponent<CSpritePoseComponent>().Pose = Pictures[Index];
            continue;
        }
        Shown[Index]->Entity.FindOrAddComponent<CPoseComponent>().Pose = Poses[Index];
    }
}

void SClothsSubsystem::OnOriginShifted(MWorld&, const FVector& Offset)
{
    const auto Shift = [&Offset](TArray<FVector>& Points)
    {
        for (FVector& Point : Points)
        {
            Point = Point - Offset;
        }
    };
    for (const TUniquePtr<FClothState>& Cloth : Cloths)
    {
        Shift(Cloth->Points);
        Shift(Cloth->Before);
        Cloth->Place.Location = Cloth->Place.Location - Offset;
        Cloth->PlaceBefore.Location = Cloth->PlaceBefore.Location - Offset;
    }
}

void SClothsSubsystem::FindCloths(MWorld& World)
{
    TSet<uint32> Known;

    // Those that are gone, whose mesh is another one, or whose shape changed are made again
    for (int32 Index = Cloths.Num() - 1; Index >= 0; --Index)
    {
        FClothState& Cloth = *Cloths[Index];
        const FEntity Entity = Cloth.Entity;
        if (Entity.IsValid() && Follow(World, Cloth))
        {
            Known.Add(Entity.GetNumber());
            continue;
        }
        if (Entity.IsValid())
        {
            Entity.RemoveComponent<CPoseComponent>();
            Entity.RemoveComponent<CSpritePoseComponent>();
        }
        Cloths.RemoveAt(Index);
    }
    TArray<FEntity> Found;
    World.Each<CClothComponent, CTransformComponent>([&Known, &Found](FEntity Entity, const CClothComponent&, const CTransformComponent&)
    {
        if (!Known.Contains(Entity.GetNumber()))
        {
            Found.Add(Entity);
        }
    });
    for (const FEntity Entity : Found)
    {
        const CTransformComponent& Transform = Entity.GetComponent<CTransformComponent>();
        const CStaticMeshComponent* const Mesh = Entity.FindComponent<CStaticMeshComponent>();
        const CSpriteComponent* const Sprite = Mesh == nullptr ? Entity.FindComponent<CSpriteComponent>() : nullptr;
        const TSharedPtr<const FMeshData> Data = Mesh != nullptr && Mesh->Mesh.IsValid() && Loader != nullptr ? Loader->FindMeshData(Mesh->Mesh) : nullptr;
        if (!Data.IsValid() && Sprite == nullptr)
        {
            if (Mesh != nullptr && Mesh->Mesh.IsValid() && Loader != nullptr)
            {
                Loader->RequestMeshData(Mesh->Mesh);
            }
            continue;
        }
        FClothState& Cloth = *Cloths.Emplace(MakeUnique<FClothState>());
        Cloth.Entity = Entity;
        Cloth.Settings = Entity.GetComponent<CClothComponent>();
        Cloth.Mesh = Data;
        Cloth.Scale = Transform.World.Scale;
        Cloth.Teleports = Transform.Teleports;
        if (Sprite != nullptr)
        {
            const FScenePlane Plane = FScenePlane::Of(World);
            Cloth.Depth = Plane.FromPlane(FVector2(), 1.0f);
            Cloth.Place = GetPlace(Transform.World, Plane);
            PlacePicture(Cloth, FindShape(World, *Sprite, Cloth.Scale), Plane);
        }
        else
        {
            Cloth.Place = GetPlace(Transform.World);
            MakeShape(Cloth, *Data);
        }
        Cloth.PlaceBefore = Cloth.Place;
        if (!Cloth.Shape.Rest.IsEmpty())
        {
            LClothStepsLibrary::Reset(Cloth);
        }
    }
}

bool SClothsSubsystem::Follow(MWorld& World, FClothState& Cloth) const
{
    const CClothComponent* const Settings = Cloth.Entity.FindComponent<CClothComponent>();
    const CTransformComponent* const Transform = Cloth.Entity.FindComponent<CTransformComponent>();
    const CStaticMeshComponent* const Mesh = Cloth.Entity.FindComponent<CStaticMeshComponent>();
    if (Settings == nullptr || Transform == nullptr || Settings->HeldAt != Cloth.Settings.HeldAt || (Mesh != nullptr) != Cloth.Mesh.IsValid())
    {
        return false;
    }
    Cloth.Settings = *Settings;
    if (Mesh != nullptr)
    {
        return Loader != nullptr && Loader->FindMeshData(Mesh->Mesh) == Cloth.Mesh && Transform->World.Scale.Equals(Cloth.Scale, 1.0e-3f);
    }

    // A picture of the same size may still be mirrored or moved
    const CSpriteComponent* const Sprite = Cloth.Entity.FindComponent<CSpriteComponent>();
    if (Sprite == nullptr)
    {
        return false;
    }
    const FSpriteShape Shape = FindShape(World, *Sprite, Transform->World.Scale);
    static constexpr float Same = 0.01f;
    if (LMathLibrary::Abs(LMathLibrary::Abs(Shape.Size.X) - LMathLibrary::Abs(Cloth.Size.X)) > Same
        || LMathLibrary::Abs(LMathLibrary::Abs(Shape.Size.Y) - LMathLibrary::Abs(Cloth.Size.Y)) > Same)
    {
        return false;
    }
    if (!(Shape.Size == Cloth.Size && Shape.Middle == Cloth.Middle))
    {
        PlacePicture(Cloth, Shape, FScenePlane::Of(World));
    }
    return true;
}

void SClothsSubsystem::MakeShape(FClothState& Cloth, const FMeshData& Data)
{
    TResult<FClothShape> Shape = LClothShapesLibrary::Make(Data, Cloth.Scale, Cloth.Settings.HeldAt);
    if (Shape.IsError())
    {
        LLogLibrary::Warning(LogCloth, "'{}' does not move as cloth: {}", Cloth.Entity.GetName(), Shape.GetError().Message);
        return;
    }
    Cloth.Shape = MoveTemp(Shape.GetValue());
    if (Cloth.Settings.HeldAt == EClothHold::Model && !Cloth.Shape.Free.Contains(0.0f))
    {
        LLogLibrary::Warning(LogCloth, "'{}' falls down: its Cloth is held at Model, but it has no mesh with a material that has the custom property ClothHeld.",
            Cloth.Entity.GetName());
    }
}

void SClothsSubsystem::PlacePicture(FClothState& Cloth, const FSpriteShape& Sprite, const FScenePlane& Plane)
{
    const bool bNew = Cloth.Shape.Rest.IsEmpty();
    if (bNew)
    {
        Cloth.Scale = FVector::One();
        MakeShape(Cloth, LClothShapesLibrary::MakeSheet(Sprite.Size, Cloth.Columns));
        if (Cloth.Shape.Rest.IsEmpty())
        {
            return;
        }
    }
    const TArray<FVector> Last = Cloth.Shape.Rest;
    LClothShapesLibrary::PlaceSheet(Cloth.Shape, Cloth.Columns, Sprite.Size, Sprite.Middle, Plane);
    const bool bTurnsX = Sprite.Size.X * Cloth.Size.X < 0.0f;
    const bool bTurnsY = Sprite.Size.Y * Cloth.Size.Y < 0.0f;
    Cloth.Size = Sprite.Size;
    Cloth.Middle = Sprite.Middle;
    if (bNew)
    {
        return;
    }

    // Each point is as far from where it rests as before, on the other side of a picture that is mirrored
    const float Angle = Plane.ToPlaneAngle(Cloth.Place.Rotation);
    const FVector Right = Plane.FromPlane(FVector2::FromAngle(Angle));
    const FVector Up = Plane.FromPlane(FVector2::FromAngle(Angle + LMathLibrary::Pi * 0.5f));
    const auto Turn = [&Right, &Up, bTurnsX, bTurnsY](const FVector& Way)
    {
        return Way - Right * (bTurnsX ? 2.0f * FVector::DotProduct(Way, Right) : 0.0f) - Up * (bTurnsY ? 2.0f * FVector::DotProduct(Way, Up) : 0.0f);
    };
    for (int32 Point = 0; Point < Cloth.Points.Num(); ++Point)
    {
        Cloth.Points[Point] = Cloth.Place.TransformPosition(Cloth.Shape.Rest[Point]) + Turn(Cloth.Points[Point] - Cloth.Place.TransformPosition(Last[Point]));
        Cloth.Before[Point] = Cloth.Points[Point];
        Cloth.Speeds[Point] = Turn(Cloth.Speeds[Point]);
    }
}

bool SClothsSubsystem::Prepare(MWorld& World, const TOptional<FRenderWind>& Wind, FClothState& Cloth) const
{
    if (Cloth.Points.IsEmpty())
    {
        return false;
    }
    const MWorldViews& Views = World.GetViews();
    const CTransformComponent& Transform = Cloth.Entity.GetComponent<CTransformComponent>();
    const FTransform Last = Cloth.Place;
    Cloth.Place = Cloth.Mesh.IsValid() ? GetPlace(Transform.World) : GetPlace(Transform.World, FScenePlane::Of(World));
    Cloth.PlaceBefore = Last;
    const FVector& Place = Cloth.Place.Location;
    Cloth.bRests = !Cloth.Entity.IsActive() || Views.GetDistance(Place) > Cloth.Settings.RestsBeyond || !Views.MaySeeWithShadow(Place, Cloth.Reach);

    // At rest, and through a portal, it goes along as it is
    if ((Cloth.bRests && !(Last == Cloth.Place)) || Cloth.Teleports != Transform.Teleports)
    {
        LClothStepsLibrary::Carry(Cloth, Last, Cloth.Place);
        Cloth.PlaceBefore = Cloth.Place;
        Cloth.Teleports = Transform.Teleports;
    }
    if (Cloth.bRests)
    {
        return false;
    }
    Cloth.bShown = false;
    Cloth.Air = LWindsLibrary::GetVelocity(Wind, Cloth.Place.Location) * Cloth.Settings.WindShare;

    // What is solid around it. A picture hangs in front of what it is attached to, such as a cape on a back
    Cloth.Bodies.SetNum(0);
    if (!Cloth.Settings.bCollides)
    {
        return true;
    }
    FVector Min = Cloth.Points[0];
    FVector Max = Cloth.Points[0];
    for (const FVector& Point : Cloth.Points)
    {
        Min = FVector::Min(Min, Point);
        Max = FVector::Max(Max, Point);
    }
    const FVector Around = FVector::One() * CloseBy;
    World.GetSolids().AddBodies(World, Min - Around, Max + Around, Cloth.Bodies);
    Cloth.Bodies.RemoveAll([&Cloth](const FSolidBody& Body)
    {
        FEntity Holder = Cloth.Entity;
        while (Holder.IsValid() && Holder != Body.Entity)
        {
            Holder = Cloth.Mesh.IsValid() ? FEntity() : Holder.GetParent();
        }
        return Holder.IsValid();
    });
    return true;
}
