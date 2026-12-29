#include "Water/Subsystems/SWaterSubsystem.h"

#include "Assets/Objects/MAssetLoader.h"
#include "Core/Jobs/Objects/MJobSystem.h"
#include "Core/Misc/Libraries/LHashLibrary.h"
#include "Water/Components/CWaterComponent.h"
#include "World/Libraries/LGeneratedChildrenLibrary.h"
#include "World/Objects/MSession.h"
#include "World/Registries/MComponentRegistry.h"
#include "World/Scenes/Libraries/LSceneLibrary.h"
#include "World/Splines/Components/CSplineComponent.h"

/** How far the pieces of a spline may stray from its curve, in centimeters */
static constexpr float SplineError = 3.0f;

SWaterSubsystem::~SWaterSubsystem() = default;

void SWaterSubsystem::RegisterSubsystem(MComponentRegistry& Types)
{
    FSubsystemType Type;
    Type.Group = ETickGroup::PrePhysics;
    Type.UsedWith = {&LReflectionLibrary::GetStruct<CWaterComponent>()};
    Type.bInEditor = true;
    Types.RegisterSubsystem<SWaterSubsystem>(MoveTemp(Type));
}

void SWaterSubsystem::Initialize(MSession& Session)
{
    Jobs = Session.FindSubsystem<MJobSystem>();
    Loader = Session.FindSubsystem<MAssetLoader>();
}

void SWaterSubsystem::OnStart(MWorld& World)
{
    OnUpdate(World, 0.0f);
}

void SWaterSubsystem::OnUpdate(MWorld& World, float)
{
    const auto Leave = [](const FMade& Made)
    {
        if (Made.Entity.IsValid())
        {
            LGeneratedChildrenLibrary::DestroyAll(Made.Entity);
        }
    };
    (void)Waters.Follow(World, Leave, [this](FMade& Made) { SetPieces(Made); });
    for (const TUniquePtr<FMade>& Made : Waters.GetRecords())
    {
        if (Made->Surface.IsValid())
        {
            Made->Surface->Update();
        }
    }
}

void SWaterSubsystem::OnEditUpdate(MWorld& World, float DeltaTime)
{
    OnUpdate(World, DeltaTime);
}

bool SWaterSubsystem::IsLoading() const
{
    return Waters.GetRecords().ContainsByPredicate([](const TUniquePtr<FMade>& Made)
    {
        return Made->Surface.IsValid() && Made->Surface->IsBuilding();
    });
}

TOptional<FWaterSurface> SWaterSubsystem::FindSurface(const FVector& Point) const
{
    TOptional<FWaterSurface> Best;
    for (const TUniquePtr<FMade>& Each : Waters.GetRecords())
    {
        const FMade& Made = *Each;
        const FWaterBody* const Body = Made.Values.Body.Get();
        if (Body == nullptr || !Made.Source.IsValid() || !Made.Entity.IsValid())
        {
            continue;
        }
        const FTransform Space = Made.Entity.ComputeWorldTransform();
        const FVector Local = Space.InverseTransformPosition(Point);
        FWaterSurface Found;
        if (!Body->FindSurface(*Made.Source, FVector2(Local.X, Local.Y), Found))
        {
            continue;
        }
        Found.Location = Space.TransformPosition(Found.Location + FVector(0.0f, 0.0f, Made.Values.Level));
        Found.Normal = Space.Rotation.RotateVector(Found.Normal);
        Found.Velocity = Space.Rotation.RotateVector(Found.Velocity);

        // The lowest surface over the point is that of the water it is in; else the highest below it
        const float Over = Found.Location.Z - Point.Z;
        const float Had = Best.IsSet() ? Best.GetValue().Location.Z - Point.Z : 0.0f;
        const bool bNearer = Over >= 0.0f ? Had < 0.0f || Over < Had : Had < 0.0f && Over > Had;
        if (!Best.IsSet() || bNearer)
        {
            Best = Found;
        }
    }
    return Best;
}

float SWaterSubsystem::GetDepth(const FVector& Point) const
{
    const TOptional<FWaterSurface> Surface = FindSurface(Point);
    return Surface.IsSet() ? LMathLibrary::Max(Surface.GetValue().Location.Z - Point.Z, 0.0f) : 0.0f;
}

void SWaterSubsystem::SetPieces(FMade& Made) const
{
    if (Loader == nullptr)
    {
        return;
    }
    if (!Made.Surface.IsValid())
    {
        Made.Surface = MakeUnique<MPieceChildren>(Jobs, *Loader, Made.Entity, "Surface");
    }
    Made.Values = Made.Entity.GetComponent<CWaterComponent>();
    const CSplineComponent* const Spline = Made.Entity.FindComponent<CSplineComponent>();
    FWaterSource Source;
    Source.Spline = MSplinePath(Spline != nullptr ? *Spline : CSplineComponent(), FTransform(), SplineError);
    Source.Flow = Made.Values.Look.Flow;
    Source.Gravity = LMathLibrary::Max(-LSceneLibrary::GetGravity(*Made.Entity.GetWorld()).Z, 1.0f);
    Made.Source = MakeShared<const FWaterSource>(MoveTemp(Source));
    TArray<FMeshPiece> Pieces;
    if (const FWaterBody* const Body = Made.Values.Body.Get())
    {
        Pieces = Body->GetPieces(*Made.Source);
    }
    for (FMeshPiece& Piece : Pieces)
    {
        Piece.Origin.Z += Made.Values.Level;
    }
    const FMeshMaterial Material = MakeMaterial(Made.Values);
    const FWaterLook& Look = Material.Water;
    const TArray<float> Looks = {
        Material.Roughness, Look.Clearness, Look.WaveHeight, Look.WaveLength, Look.Flow, Look.Foam};

    // Each piece changes on its own, so all of them have one layout
    MMeshPartition& Partition = Made.Surface->Choose(0);
    Partition.SetMaterials({Material}, LHashLibrary::Floats(LMathLibrary::BitCast<uint32>(Made.Values.Color), Looks));
    Partition.SetPieces(Pieces, [Body = Made.Values.Body, Shared = Made.Source](int32 Piece)
    {
        return Body.Get()->MakePiece(*Shared, Piece);
    });
    Made.Surface->ShowAll();
}

FMeshMaterial SWaterSubsystem::MakeMaterial(const CWaterComponent& Values)
{
    FMeshMaterial Material;
    Material.Kind = EMaterialKind::Water;
    Material.BaseColor = FLinearColor::FromColor(Values.Color);
    Material.Roughness = Values.Roughness;
    Material.Water = Values.Look;
    return Material;
}
