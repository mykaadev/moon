#include "Water/Objects/MFloatingBodies.h"

#include "Core/Jobs/Objects/MJobSystem.h"
#include "Core/Profiling/Libraries/LTraceLibrary.h"
#include "Water/Subsystems/SWaterSubsystem.h"
#include "Water/Types/FFloatingEvents.h"
#include "World/Debug/Libraries/LDebugLinesLibrary.h"
#include "World/Scenes/Libraries/LSceneLibrary.h"

/** How far a point is from the middle of its box, as a share of half its size. With this one the points turn as hard to a side as a full box */
static constexpr float PointShare = 0.5773503f;

/** A side of a box thinner than this has its points in the middle, in centimeters, as in a 2D scene */
static constexpr float LeastHalf = 0.5f;

/** The most of its speed that water takes from a body in one step, so that it never turns it around */
static constexpr float MostSlowed = 0.5f;

/** How many bodies one thread takes at once */
static constexpr int32 BodiesPerBatch = 32;

/** How long the line of a push is that holds the whole body up, in centimeters */
static constexpr float DrawnLength = 100.0f;

void MFloatingBodies::Update(MWorld& World, const SWaterSubsystem& Water, MJobSystem* Jobs, float DeltaTime)
{
    (void)Floats.Follow(World, [](const FFloat&) {}, [](const FFloat&) {});
    const TArray<TUniquePtr<FFloat>>& All = Floats.GetRecords();
    if (All.IsEmpty())
    {
        return;
    }
    ENGINE_TRACE_SCOPE("Water.Float");
    const FScenePlane Plane = FScenePlane::Of(World);
    bFromAbove = Plane.bFlat && Plane.Plane == EScenePlane::TopDown;
    Gravity = LSceneLibrary::GetGravity(World);
    Gravity = Plane.bFlat ? Plane.FromPlane(Plane.ToPlane(Gravity)) : Gravity;

    MWorldSolids& Solids = World.GetSolids();
    MJobSystem::RunEach(Jobs, All.Num(), BodiesPerBatch, [&](int32 Index) { Push(*All[Index], Solids, Water, DeltaTime); });
    bWakes = false;

    // An event may change the bodies, so all pushes come first
    TArray<FEntity> Changed;
    for (const TUniquePtr<FFloat>& Float : All)
    {
        for (int32 Index = 0; Index < Float->PointCount; ++Index)
        {
            Solids.AddForceAt(Float->Entity, Float->Forces[Index], Float->Points[Index]);
        }
        if (Float->bWet != Float->bWasWet)
        {
            Float->bWasWet = Float->bWet;
            Changed.Add(Float->Entity);
        }
    }
    for (const FEntity Entity : Changed)
    {
        const FFloat* const Float = Floats.Find(Entity);
        const FFloatingEvents* const Events = Entity.IsValid() ? Entity.FindComponent<FFloatingEvents>() : nullptr;
        if (Float == nullptr || Events == nullptr)
        {
            continue;
        }
        if (Float->bWet)
        {
            const FWaterTouch Touch = Float->Touch;
            Events->OnEnterWater.Broadcast(World, Touch);
        }
        else
        {
            Events->OnLeaveWater.Broadcast(World);
        }
    }
}

void MFloatingBodies::Push(FFloat& Float, const MWorldSolids& Solids, const SWaterSubsystem& Water, float DeltaTime) const
{
    Float.PointCount = 0;
    const TOptional<FLooseBody> Found = Solids.FindLooseBody(Float.Entity);
    if (!Found.IsSet())
    {
        Float.bWet = false;
        return;
    }

    // What lies still stays so, unless waves lift it
    const FLooseBody& Body = Found.GetValue();
    if (Body.bRests && !bWakes && !(Float.bWet && Float.bWaves))
    {
        return;
    }
    const CFloatingComponent& Values = Float.Entity.GetComponent<CFloatingComponent>();
    const FVector Middle = (Body.Min + Body.Max) * 0.5f;
    const FVector Half = (Body.Max - Body.Min) * 0.5f;
    const FVector X = Body.Place.Rotation.RotateVector(FVector(Half.X, 0.0f, 0.0f));
    const FVector Y = Body.Place.Rotation.RotateVector(FVector(0.0f, Half.Y, 0.0f));
    const FVector Z = Body.Place.Rotation.RotateVector(FVector(0.0f, 0.0f, Half.Z));
    const FVector Center = Body.Place.TransformPosition(Middle);

    // Each point stands for a part of the box, whose middle is nearer to that of the box, and which reaches so far up and down from there
    const float Reach = LMathLibrary::Max((LMathLibrary::Abs(X.Z) + LMathLibrary::Abs(Y.Z) + LMathLibrary::Abs(Z.Z)) * 0.5f, 1.0f);
    const int32 CountX = Half.X > LeastHalf ? 2 : 1;
    const int32 CountY = Half.Y > LeastHalf ? 2 : 1;
    const int32 CountZ = Half.Z > LeastHalf ? 2 : 1;
    const int32 Count = CountX * CountY * CountZ;
    const float Share = Body.Mass / static_cast<float>(Count);

    // Both go by the weight of the water that makes place for the body. So what lies still in the water is slowed by Drag, light or heavy
    const float Lighter = 1.0f / LMathLibrary::Max(Values.UnderWater, 0.01f);
    const FVector Lift = Gravity * (-Body.GravityScale * Lighter);
    const float Slows = LMathLibrary::Min(Values.Drag * Lighter, MostSlowed / DeltaTime);
    const FVector Turning = Body.Turning * LMathLibrary::DegreesToRadians(1.0f);
    const auto GetSide = [](int32 Index, int32 Sides) { return Sides == 1 ? 0.0f : Index == 0 ? -PointShare : PointShare; };

    bool bWaves = false;
    bool bWet = false;
    for (int32 Index = 0; Index < Count; ++Index)
    {
        const FVector Point = Center + X * GetSide(Index % CountX, CountX) + Y * GetSide(Index / CountX % CountY, CountY)
            + Z * GetSide(Index / (CountX * CountY), CountZ);
        const TOptional<FWaterSurface> Asked = Water.FindSurface(Point);
        if (!Asked.IsSet())
        {
            continue;
        }
        const FWaterSurface& Surface = Asked.GetValue();
        float Under = Surface.Depth > 0.0f ? 1.0f : 0.0f;
        if (!bFromAbove)
        {
            const float Wave = Values.Waves > 0.0f ? Water.GetWaveHeight(Surface) * Values.Waves : 0.0f;
            bWaves |= Wave != 0.0f;
            const float PartHeight = Center.Z + (Point.Z - Center.Z) * (0.5f / PointShare);
            Under = LMathLibrary::Clamp((Surface.Location.Z + Wave - PartHeight) / (2.0f * Reach) + 0.5f, 0.0f, 1.0f);
        }
        if (Under <= 0.0f)
        {
            continue;
        }
        const FVector Speed = Body.Velocity + FVector::CrossProduct(Turning, Point - Body.Middle) - Surface.Velocity;
        if (!bWet && !Float.bWet)
        {
            Float.Touch.Water = Surface.Water;
            Float.Touch.Location = bFromAbove ? Point : FVector(Point.X, Point.Y, Surface.Location.Z);
            Float.Touch.Velocity = Body.Velocity - Surface.Velocity;
        }
        bWet = true;
        Float.Points[Float.PointCount] = Point;
        Float.Forces[Float.PointCount] = (Lift - Speed * Slows) * (Share * Under);
        ++Float.PointCount;
    }
    Float.bWet = bWet;
    Float.bWaves = bWaves;
    Float.Weight = Body.Mass * Gravity.Length();
}

void MFloatingBodies::AddDebugShapes(FColor Color, TArray<FDebugShape>& Out) const
{
    for (const TUniquePtr<FFloat>& Float : Floats.GetRecords())
    {
        for (int32 Index = 0; Index < Float->PointCount; ++Index)
        {
            const FVector& Point = Float->Points[Index];
            LDebugLinesLibrary::AddArrow(Out, Color, Point, Point + Float->Forces[Index] * (DrawnLength / LMathLibrary::Max(Float->Weight, 1.0f)));
        }
    }
}
