#include "Water/Subsystems/SWaterSubsystem.h"

#include "Assets/Objects/MAssetLoader.h"
#include "Core/Jobs/Objects/MJobSystem.h"
#include "Core/Misc/Libraries/LHashLibrary.h"
#include "Core/Profiling/Libraries/LTraceLibrary.h"
#include "Rendering/Types/RenderingTypes.h"
#include "Water/Components/CWaterComponent.h"
#include "Water/Libraries/LFlatWaterLibrary.h"
#include "Water/Libraries/LWaterMeshesLibrary.h"
#include "Water/Libraries/LWavesLibrary.h"
#include "Water/Objects/MFloatingBodies.h"
#include "World/Components/CTransformComponent.h"
#include "World/Debug/Libraries/LDebugLinesLibrary.h"
#include "World/Debug/Registries/MDebugCategoryRegistry.h"
#include "World/Debug/Subsystems/SDebugDrawSubsystem.h"
#include "World/Libraries/LGeneratedChildrenLibrary.h"
#include "World/Objects/MSession.h"
#include "World/Registries/MComponentRegistry.h"
#include "World/Scenes/Libraries/LSceneLibrary.h"
#include "World/Splines/Components/CSplineComponent.h"

/** How far the pieces of a spline may stray from its curve, in centimeters */
static constexpr float SplineError = 3.0f;

/** The same in a 2D scene, where one is near and sees each corner of a shore */
static constexpr float FlatSplineError = 0.4f;

/** The overlay of the surfaces, as the console's show and the setting debug.Show write it, and its color */
static constexpr FStringView SurfaceCategory = "water";
static constexpr FColor SurfaceColor = FColor(90, 200, 255);

/** The same for what floats */
static constexpr FStringView FloatingCategory = "floating";
static constexpr FColor FloatingColor = FColor(255, 190, 70);

/** How far apart the arrows of the flow are, and how long they are for each centimeter per second */
static constexpr float ArrowSpacing = 300.0f;
static constexpr float ArrowSeconds = 0.5f;

SWaterSubsystem::SWaterSubsystem()
    : Floating(MakeUnique<MFloatingBodies>())
{
}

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

void SWaterSubsystem::OnFixedUpdate(MWorld& World, float FixedDeltaTime)
{
    if (TakePlaces())
    {
        Floating->Wake();
    }
    WaveTime = LWavesLibrary::GetTime(World.GetTime());
    Floating->Update(World, *this, Jobs, FixedDeltaTime);
}

bool SWaterSubsystem::TakePlaces()
{
    bool bMoved = false;
    for (const TUniquePtr<FMade>& Made : Waters.GetRecords())
    {
        if (Made->Entity.IsValid())
        {
            const FTransform Now = Made->Entity.ComputeWorldTransform();
            bMoved |= Now != Made->Space;
            Made->Space = Now;
        }
    }
    return bMoved;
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
    const FScenePlane Now = FScenePlane::Of(World);
    const bool bOther = Now != Plane;
    Plane = Now;
    if (Waters.Follow(World, Leave, [this](FMade& Made) { Make(Made); }))
    {
        Floating->Wake();
    }
    (void)TakePlaces();
    for (const TUniquePtr<FMade>& Made : Waters.GetRecords())
    {
        if (bOther && Made->Entity.IsValid())
        {
            Make(*Made);
        }
    }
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
        const FTransform& Space = Made.Space;
        const FVector Local = Space.InverseTransformPosition(Point);
        const FVector2 Flat = FVector2(Local.X, Local.Y);
        FWaterSurface Found;
        Found.Water = Made.Entity;
        Found.Along = Flat;
        if (Made.Cuts.IsEmpty() ? !Body->FindSurface(*Made.Source, Flat, Found) : !LFlatWaterLibrary::FindSurface(Made.Cuts, Made.Source->Flow, FVector2(Local.Y, Local.Z), Found))
        {
            continue;
        }
        Found.Location = Space.TransformPosition(Made.Cuts.IsEmpty() ? Found.Location + FVector(0.0f, 0.0f, Made.Values.Level) : Found.Location);
        const bool bFromAbove = Plane.bFlat && Plane.Plane == EScenePlane::TopDown;
        Found.Depth = bFromAbove ? LMathLibrary::Min(Body->GetShoreDistance(*Made.Source, Flat), GetReach(Made.Values))
                                 : LMathLibrary::Max(Found.Location.Z - Point.Z, 0.0f);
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
    return Surface.IsSet() ? Surface.GetValue().Depth : 0.0f;
}

float SWaterSubsystem::GetWaveHeight(const FWaterSurface& Surface) const
{
    const FMade* const Made = Waters.Find(Surface.Water);
    return Made != nullptr ? LWavesLibrary::GetHeight(Made->Values.Look, Surface.Along, WaveTime) : 0.0f;
}

void SWaterSubsystem::Make(FMade& Made) const
{
    Made.Values = Made.Entity.GetComponent<CWaterComponent>();
    Made.Space = Made.Entity.ComputeWorldTransform();
    const CSplineComponent* const Spline = Made.Entity.FindComponent<CSplineComponent>();
    FWaterSource Source;
    LWaterMeshesLibrary::SetSpline(
        Source, MSplinePath(Spline != nullptr ? *Spline : CSplineComponent(), FTransform(), Plane.bFlat ? FlatSplineError : SplineError));
    Source.Level = Made.Values.Level;
    Source.Flow = Made.Values.Look.Flow;
    Source.Gravity = LMathLibrary::Max(-LSceneLibrary::GetGravity(*Made.Entity.GetWorld()).Z, 1.0f);
    Made.Source = MakeShared<const FWaterSource>(MoveTemp(Source));
    Made.Flat = nullptr;
    Made.Cuts.Clear();
    if (!Plane.bFlat)
    {
        SetPieces(Made);
        return;
    }
    if (Made.Surface.IsValid())
    {
        Made.Surface.Reset();
        LGeneratedChildrenLibrary::DestroyAll(Made.Entity);
    }
    SetFlat(Made);
}

float SWaterSubsystem::GetReach(const CWaterComponent& Values)
{
    return LMathLibrary::Max(Values.Look.Clearness * 6.0f, Values.Look.Foam);
}

void SWaterSubsystem::SetFlat(FMade& Made) const
{
    const FWaterBody* const Body = Made.Values.Body.Get();
    if (Body == nullptr)
    {
        return;
    }
    ENGINE_TRACE_SCOPE("Water.MakeFlat");
    if (Plane.Plane == EScenePlane::Side)
    {
        Made.Cuts = Body->GetCuts(*Made.Source);
    }
    static constexpr float LeastError = 4.0f;
    const float Error = LMathLibrary::Max(Made.Values.Look.Foam * 0.25f, LeastError);
    Made.Flat = MakeShared<const FFlatWaterMesh>(!Made.Cuts.IsEmpty() ? LFlatWaterLibrary::MakeCut(Made.Cuts, Made.Values.Look.WaveHeight)
                                                                      : LFlatWaterLibrary::MakeSurface(*Body, *Made.Source, GetReach(Made.Values), Error));
}

void SWaterSubsystem::AddToView(MWorld& World, FSceneView& View) const
{
    const float Blend = World.GetDrawnBlend();
    for (const TUniquePtr<FMade>& Made : Waters.GetRecords())
    {
        if (!Made->Flat.IsValid() || !Made->Entity.IsValid())
        {
            continue;
        }
        const CTransformComponent& Transform = Made->Entity.GetComponent<CTransformComponent>();
        FRenderFlatWater& Water = View.Waters.Emplace();
        Water.Entity = Made->Entity;
        Water.Mesh = Made->Flat;
        Water.Place = Transform.bMoved ? FTransform::Blend(Transform.PreviousWorld, Transform.World, Blend) : Transform.World;
        Water.Color = FLinearColor::FromColor(Made->Values.Color);
        Water.Look = Made->Values.Look;
        Water.DrawOrder = Made->Values.DrawOrder;
    }
}

bool SWaterSubsystem::FindBounds(FEntity Entity, FVector& OutMin, FVector& OutMax) const
{
    // In a 3D scene its surface is a child with a mesh, which has a box already
    const TUniquePtr<FMade>* const Made = Waters.GetRecords().FindByPredicate([Entity](const TUniquePtr<FMade>& Each) { return Each->Entity == Entity; });
    if (Made == nullptr || !(*Made)->Flat.IsValid() || (*Made)->Flat->Corners.IsEmpty())
    {
        return false;
    }
    const FTransform Space = Entity.ComputeWorldTransform();
    OutMin = Space.TransformPosition((*Made)->Flat->Corners[0].Place);
    OutMax = OutMin;
    for (const FFlatWaterCorner& Corner : (*Made)->Flat->Corners)
    {
        const FVector Place = Space.TransformPosition(Corner.Place);
        OutMin = FVector::Min(OutMin, Place);
        OutMax = FVector::Max(OutMax, Place);
    }
    return true;
}

void SWaterSubsystem::RegisterCategories(MDebugCategoryRegistry& Categories)
{
    Categories.Register(FDebugCategory(FName::FromRuntime(SurfaceCategory), "Water Surfaces", "World", SurfaceColor));
    Categories.Register(FDebugCategory(FName::FromRuntime(FloatingCategory), "Floating Bodies", "World", FloatingColor));
}

void SWaterSubsystem::AddDebugShapes(MWorld&, const SDebugDrawSubsystem& Debug, float, TArray<FDebugShape>& Out) const
{
    if (Debug.IsShown(FloatingCategory))
    {
        Floating->AddDebugShapes(FloatingColor, Out);
    }
    if (!Debug.IsShown(SurfaceCategory))
    {
        return;
    }
    for (const TUniquePtr<FMade>& Each : Waters.GetRecords())
    {
        const FMade& Made = *Each;
        const FWaterBody* const Body = Made.Values.Body.Get();
        if (Body == nullptr || !Made.Source.IsValid() || !Made.Entity.IsValid())
        {
            continue;
        }

        // The edge of what is shown: the sides that only one triangle has. A 2D scene has the triangles already
        const FTransform Space = Made.Entity.ComputeWorldTransform();
        const FFlatWaterMesh Mesh = Made.Flat.IsValid() ? *Made.Flat : LFlatWaterLibrary::MakeSurface(*Body, *Made.Source, 0.0f, 1.0f);
        const FVector Raised = Made.Cuts.IsEmpty() ? FVector(0.0f, 0.0f, Made.Values.Level) : FVector();
        TMap<uint64, int32> Uses;
        const auto GetKey = [](int32 From, int32 To)
        {
            return static_cast<uint64>(LMathLibrary::Min(From, To)) << 32 | static_cast<uint64>(LMathLibrary::Max(From, To));
        };
        for (int32 Index = 0; Index < Mesh.Indices.Num(); ++Index)
        {
            ++Uses.FindOrAdd(GetKey(Mesh.Indices[Index], Mesh.Indices[Index - Index % 3 + (Index + 1) % 3]));
        }
        FVector Before = FVector(LMathLibrary::MaxFloat, 0.0f, 0.0f);
        for (int32 Index = 0; Index < Mesh.Indices.Num(); ++Index)
        {
            const int32 From = Mesh.Indices[Index];
            const int32 To = Mesh.Indices[Index - Index % 3 + (Index + 1) % 3];
            const FVector Start = Space.TransformPosition(Mesh.Corners[From].Place + Raised);
            if (*Uses.Find(GetKey(From, To)) == 1)
            {
                LDebugLinesLibrary::AddLine(Out, SurfaceColor, Start, Space.TransformPosition(Mesh.Corners[To].Place + Raised));
            }

            // How it flows, asked for as a game does
            if (Made.Source->Flow == 0.0f || (Start - Before).Length() < ArrowSpacing)
            {
                continue;
            }
            Before = Start;
            if (const TOptional<FWaterSurface> Surface = FindSurface(Start); Surface.IsSet())
            {
                const FVector& At = Surface.GetValue().Location;
                LDebugLinesLibrary::AddArrow(Out, SurfaceColor, At, At + Surface.GetValue().Velocity * ArrowSeconds);
            }
        }
    }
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
