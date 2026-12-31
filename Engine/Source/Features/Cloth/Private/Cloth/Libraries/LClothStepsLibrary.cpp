#include "Cloth/Libraries/LClothStepsLibrary.h"

#include "Cloth/Types/FClothState.h"

// In how many parts a step is solved
static constexpr int32 PartsPerStep = 8;

// Half of what a cubic meter of air weighs, in kilograms, times how much a flat sheet catches
static constexpr float AirPressure = 0.75f;

// The most of the difference to the air's speed that a point takes on in one part of a step, so light cloth stays calm in a storm
static constexpr float MostTaken = 0.2f;

// The most that a point moves in a second, in centimeters
static constexpr float MostSpeed = 6000.0f;

// How much of the way along a collider a point loses
static constexpr float Grip = 0.3f;

void LClothStepsLibrary::Reset(FClothState& Cloth)
{
    // A sheet that is perfectly flat never begins to fold, so each point starts with a little push of its own, in centimeters per second
    static constexpr float Nudge = 3.0f;
    const int32 Count = Cloth.Shape.Rest.Num();
    Cloth.Points.SetNum(Count);
    Cloth.Before.SetNum(Count);
    Cloth.Speeds.SetNum(Count);
    for (int32 Index = 0; Index < Count; ++Index)
    {
        Cloth.Points[Index] = Cloth.Place.TransformPosition(Cloth.Shape.Rest[Index]);
        Cloth.Before[Index] = Cloth.Points[Index];
        const float Own = static_cast<float>(Index);
        Cloth.Speeds[Index] = FVector(LMathLibrary::Sin(Own * 1.3f), LMathLibrary::Sin(Own * 2.1f), LMathLibrary::Sin(Own * 3.7f)) * Nudge;
    }
}

void LClothStepsLibrary::Carry(FClothState& Cloth, const FTransform& From, const FTransform& To)
{
    const FQuat Back = From.Rotation.Inverse();
    for (int32 Index = 0; Index < Cloth.Points.Num(); ++Index)
    {
        Cloth.Points[Index] = To.TransformPosition(Back.RotateVector(Cloth.Points[Index] - From.Location));
        Cloth.Before[Index] = Cloth.Points[Index];
        Cloth.Speeds[Index] = To.Rotation.RotateVector(Back.RotateVector(Cloth.Speeds[Index]));
    }
}

void LClothStepsLibrary::Step(FClothState& Cloth, float DeltaTime)
{
    const FClothShape& Shape = Cloth.Shape;
    const int32 Count = Cloth.Points.Num();
    const float PartTime = DeltaTime / static_cast<float>(PartsPerStep);
    const float Kept = LMathLibrary::Exp(-8.0f * Cloth.Settings.Damping * Cloth.Settings.Damping * PartTime) * PartTime;
    Cloth.Before = Cloth.Points;
    Cloth.Time += DeltaTime;
    FWork Work;
    for (TArray<FFloat4>* const Each : {&Work.Points, &Work.From, &Work.Speeds, &Work.Air, &Work.Meets, &Work.Gained})
    {
        Each->SetNum(Count + 1);
        (*Each)[Count] = FFloat4(0.0f);
    }

    // What the entity holds goes from where it was to where it is
    TArray<int32> Held;
    for (int32 Index = 0; Index < Count; ++Index)
    {
        Work.Points[Index] = LFoursLibrary::From(Cloth.Points[Index]);
        Work.Speeds[Index] = LFoursLibrary::From(Cloth.Speeds[Index]);
        if (Shape.Free[Index] == 0.0f)
        {
            Held.Add(Index);
        }
    }
    AddAir(Cloth, Work);
    FFloat4* const Points = Work.Points.GetData();
    FFloat4* const From = Work.From.GetData();
    FFloat4* const Speeds = Work.Speeds.GetData();
    for (int32 Part = 0; Part < PartsPerStep; ++Part)
    {
        const float Share = static_cast<float>(Part + 1) / static_cast<float>(PartsPerStep);
        Push(Cloth, PartTime, Work);
        for (int32 Index = 0; Index < Count; ++Index)
        {
            From[Index] = Points[Index];
            Points[Index] += Speeds[Index] * Kept;
        }
        for (const int32 Index : Held)
        {
            const FVector Start = Cloth.PlaceBefore.TransformPosition(Shape.Rest[Index]);
            Points[Index] = LFoursLibrary::From(Start + (Cloth.Place.TransformPosition(Shape.Rest[Index]) - Start) * Share);
        }
        Pull(Shape.Folds, Cloth.Settings.Stiffness * Cloth.Settings.Stiffness, Points);
        HoldBack(Shape, Points);
        Pull(Shape.Edges, 1.0f, Points);
        for (const FSolidBody& Body : Cloth.Bodies)
        {
            PushOut(Cloth, Body, Share, Work);
        }
        for (int32 Index = 0; Index < Count; ++Index)
        {
            const FFloat4 Speed = (Points[Index] - From[Index]) / PartTime;
            const float Square = LFoursLibrary::Dot(Speed, Speed);
            Speeds[Index] = Square > MostSpeed * MostSpeed ? Speed * (MostSpeed / LMathLibrary::Sqrt(Square)) : Speed;
        }
    }
    for (int32 Index = 0; Index < Count; ++Index)
    {
        Cloth.Points[Index] = LFoursLibrary::ToVector(Work.Points[Index]);
        Cloth.Speeds[Index] = LFoursLibrary::ToVector(Work.Speeds[Index]);
    }
}

void LClothStepsLibrary::AddAir(const FClothState& Cloth, FWork& Work)
{
    const float Speed = Cloth.Air.Length();
    const FFloat4 Air = LFoursLibrary::From(Cloth.Air);
    if (Speed < 1.0f)
    {
        for (int32 Index = 0; Index < Cloth.Points.Num(); ++Index)
        {
            Work.Air[Index] = Air;
        }
        return;
    }

    // Eddies about a meter long travel with the wind, and blow to its sides and up and down, or off and along a picture
    static constexpr float Turn = 1.0f / (2.0f * LMathLibrary::Pi);
    const FVector Way = Cloth.Air / Speed;
    const FFloat4 Along = LFoursLibrary::From(Way);
    const bool bPicture = !(Cloth.Depth == FVector::Zero());
    const FFloat4 Aside = LFoursLibrary::From(bPicture ? Cloth.Depth : FVector(-Way.Y, Way.X, 0.0f)) * Speed;
    const FFloat4 Up = LFoursLibrary::From(bPicture ? FVector::CrossProduct(Way, Cloth.Depth) : FVector::Up());
    const FFloat4 Center = LFoursLibrary::From(Cloth.Place.Location);
    const float Gone = 0.7f * Speed * Cloth.Time;
    for (int32 Index = 0; Index < Cloth.Points.Num(); ++Index)
    {
        const FFloat4 Away = Work.Points[Index] - Center;
        const float Far = LFoursLibrary::Dot(Away, Along) - Gone;
        const FFloat4 Waves = LFoursLibrary::SinTurns(
            Far * LFoursLibrary::Make(0.037f * Turn, 0.081f * Turn, 0.053f * Turn, 0.0f) + LFoursLibrary::Dot(Away, Up) * LFoursLibrary::Make(0.011f * Turn, -0.023f * Turn, 0.031f * Turn, 0.0f)
            + LFoursLibrary::Make(0.0f, 1.7f * Turn, 4.1f * Turn, 0.0f));
        Work.Air[Index] = Air + Aside * (0.3f * Waves.x + 0.18f * Waves.y) + Up * (Speed * 0.12f * Waves.z);
    }
}

void LClothStepsLibrary::Push(const FClothState& Cloth, float DeltaTime, FWork& Work)
{
    // Plain pointers, as this runs for every triangle in every part of a step
    const FClothShape& Shape = Cloth.Shape;
    const int32 Count = Cloth.Points.Num();
    const FFloat4* const Points = Work.Points.GetData();
    const FFloat4* const Air = Work.Air.GetData();
    const float* const Free = Shape.Free.GetData();
    const float* const Shares = Shape.Shares.GetData();
    FFloat4* const Speeds = Work.Speeds.GetData();
    FFloat4* const Meets = Work.Meets.GetData();
    FFloat4* const Gained = Work.Gained.GetData();
    const FFloat4 Fall = LFoursLibrary::Make(Cloth.Gravity.X * DeltaTime, Cloth.Gravity.Y * DeltaTime, Cloth.Gravity.Z * DeltaTime, 0.0f);
    for (int32 Index = 0; Index < Count; ++Index)
    {
        Speeds[Index] += Fall * Free[Index];
        Meets[Index] = (Air[Index] - Speeds[Index]) * (1.0f / 3.0f);
        Gained[Index] = FFloat4(0.0f);
    }

    // Air pushes along the normal of each triangle, with the square of how fast it meets it, which is in meters per second here
    const FFloat4 Pressure = FFloat4(AirPressure * 0.01f / Cloth.Settings.Weight * DeltaTime);
    for (const FClothShape::FTriangles& Four : Shape.Fours)
    {
        FFloat4 Sides[4];
        FFloat4 Along[4];
        for (int32 Lane = 0; Lane < 4; ++Lane)
        {
            const int32 A = Four.A[Lane];
            const int32 B = Four.B[Lane];
            const int32 C = Four.C[Lane];
            Sides[Lane] = LFoursLibrary::Cross(Points[B] - Points[A], Points[C] - Points[A]);
            Along[Lane] = (Meets[A] + Meets[B] + Meets[C]) * Sides[Lane];
        }
        const FFloat4 Square = LFoursLibrary::Max(
            LFoursLibrary::AddUp(Sides[0] * Sides[0], Sides[1] * Sides[1], Sides[2] * Sides[2], Sides[3] * Sides[3]), FFloat4(1.0e-12f));
        const FFloat4 Shrink = 1.0f / __builtin_elementwise_sqrt(Square);
        const FFloat4 Fast = LFoursLibrary::AddUp(Along[0], Along[1], Along[2], Along[3]) * Shrink;
        const FFloat4 Share = Fast * LFoursLibrary::Min(Pressure * __builtin_elementwise_abs(Fast), FFloat4(MostTaken)) * Shrink;
        for (int32 Lane = 0; Lane < 4; ++Lane)
        {
            const FFloat4 Speed = Sides[Lane] * Share[Lane];
            Gained[Four.A[Lane]] += Speed;
            Gained[Four.B[Lane]] += Speed;
            Gained[Four.C[Lane]] += Speed;
        }
    }

    // All triangles around a point push it, each as much as it belongs to it
    for (int32 Index = 0; Index < Count; ++Index)
    {
        if (Free[Index] != 0.0f)
        {
            Speeds[Index] += Gained[Index] / Shares[Index];
        }
    }
}

void LClothStepsLibrary::Pull(const TArray<FClothShape::FThreads>& Threads, float Share, FFloat4* Points)
{
    if (Share <= 0.0f)
    {
        return;
    }
    for (const FClothShape::FThreads& Four : Threads)
    {
        FFloat4 Ways[4];
        for (int32 Lane = 0; Lane < 4; ++Lane)
        {
            Ways[Lane] = Points[Four.B[Lane]] - Points[Four.A[Lane]];
        }
        const FFloat4 Length = __builtin_elementwise_sqrt(LFoursLibrary::Max(
            LFoursLibrary::AddUp(Ways[0] * Ways[0], Ways[1] * Ways[1], Ways[2] * Ways[2], Ways[3] * Ways[3]), FFloat4(1.0e-8f)));
        const FFloat4 Wrong = (Length - Four.Length) / Length * Share;
        const FFloat4 ShareA = Wrong * Four.ShareA;
        const FFloat4 ShareB = Wrong * Four.ShareB;
        for (int32 Lane = 0; Lane < 4; ++Lane)
        {
            Points[Four.A[Lane]] += Ways[Lane] * ShareA[Lane];
            Points[Four.B[Lane]] -= Ways[Lane] * ShareB[Lane];
        }
    }
}

void LClothStepsLibrary::HoldBack(const FClothShape& Shape, FFloat4* Points)
{
    const int32* const Anchors = Shape.Anchors.GetData();
    const float* const Lengths = Shape.AnchorLengths.GetData();
    for (int32 Index = 0; Index < Shape.Anchors.Num(); ++Index)
    {
        if (Anchors[Index] == IndexNone)
        {
            continue;
        }
        const FFloat4 Anchor = Points[Anchors[Index]];
        const FFloat4 Away = Points[Index] - Anchor;
        const float Square = LFoursLibrary::Dot(Away, Away);
        if (Square > Lengths[Index] * Lengths[Index])
        {
            Points[Index] = Anchor + Away * (Lengths[Index] / LMathLibrary::Sqrt(Square));
        }
    }
}

void LClothStepsLibrary::PushOut(const FClothState& Cloth, const FSolidBody& Body, float Share, FWork& Work)
{
    const FTransform Place = FTransform::Blend(Body.Before, Body.Now, Share);
    const FQuat Back = Place.Rotation.Inverse();
    const float Distance = Cloth.Settings.Distance;
    const float Round = Body.Radius + Distance;
    const FVector Half = Body.HalfSize + FVector::One() * Distance;
    const FFloat4 Middle = LFoursLibrary::From(Place.Location);
    const FFloat4 AxisX = LFoursLibrary::From(Back.RotateVector(FVector(1.0f, 0.0f, 0.0f)));
    const FFloat4 AxisY = LFoursLibrary::From(Back.RotateVector(FVector(0.0f, 1.0f, 0.0f)));
    const FFloat4 AxisZ = LFoursLibrary::From(Back.RotateVector(FVector(0.0f, 0.0f, 1.0f)));

    // The box around it, and any number above 0 behind that
    const FFloat4 Reach = Body.Radius > 0.0f ? LFoursLibrary::Make(Round, Round, Body.HalfLength + Round, 1.0f) : LFoursLibrary::Make(Half.X, Half.Y, Half.Z, 1.0f);
    const FFloat4* const Points = Work.Points.GetData();

    // How far the collider itself moves in this part
    const FVector Drag = (Body.Now.Location - Body.Before.Location) / static_cast<float>(PartsPerStep);
    for (int32 Index = 0; Index < Cloth.Points.Num(); ++Index)
    {
        const FFloat4 Way = Points[Index] - Middle;
        const FFloat4 Inside = Way.xxxx * AxisX + Way.yyyy * AxisY + Way.zzzz * AxisZ;
        if (!__builtin_reduce_and(__builtin_elementwise_abs(Inside) < Reach) || Cloth.Shape.Free[Index] == 0.0f)
        {
            continue;
        }
        const FVector Local = LFoursLibrary::ToVector(Inside);
        FVector Out = Local;
        if (Body.Radius > 0.0f)
        {
            // Away from the closest place on the line between the ends
            const FVector Closest(0.0f, 0.0f, LMathLibrary::Clamp(Local.Z, -Body.HalfLength, Body.HalfLength));
            const FVector Away = Local - Closest;
            const float Far = Away.Length();
            if (Far >= Round)
            {
                continue;
            }
            Out = Closest + (Far > 1.0e-3f ? Away / Far : FVector::Forward()) * Round;
        }
        else
        {
            // Through the closest side
            const FVector Deep = Half - Local.GetAbs();
            if (Deep.GetMin() <= 0.0f)
            {
                continue;
            }
            const int32 Axis = Deep.X <= Deep.Y && Deep.X <= Deep.Z ? 0 : (Deep.Y <= Deep.Z ? 1 : 2);
            Out[Axis] = (Local[Axis] < 0.0f ? -1.0f : 1.0f) * Half[Axis];
        }
        const FVector Outside = Place.TransformPosition(Out);
        const FVector Normal = (Outside - LFoursLibrary::ToVector(Work.Points[Index])).GetSafeNormal();

        // What slides along it is held back, as far as it moves against the collider itself
        const FVector Slid = Outside - LFoursLibrary::ToVector(Work.From[Index]) - Drag;
        Work.Points[Index] = LFoursLibrary::From(Outside - (Slid - Normal * FVector::DotProduct(Slid, Normal)) * Grip);
    }
}
