#include "Particles/Types/ParticleModules.h"

#include "Particles/Types/FParticleScene.h"
#include "Particles/Types/FParticleTable.h"

FParticleBirths FParticleRateModule::Appear(const FParticleMoment& Moment) const
{
    FParticleBirths Births;
    Births.Count = PerSecond.Get(Moment, Moment.Random->Fraction()) * Moment.DeltaTime;
    return Births;
}

FParticleBirths FParticleBurstModule::Appear(const FParticleMoment& Moment) const
{
    FParticleBirths Births;
    Births.bAtOnce = true;
    if (Moment.Passes(At))
    {
        Births.Count = LMathLibrary::Round(Count.Get(Moment, Moment.Random->Fraction()));
    }
    return Births;
}

FParticleBirths FParticleDistanceModule::Appear(const FParticleMoment& Moment) const
{
    static constexpr float CentimetersPerMeter = 100.0f;
    FParticleBirths Births;
    Births.Count = PerMeter.Get(Moment, Moment.Random->Fraction()) * (Moment.Place.Location - Moment.Before.Location).Length() / CentimetersPerMeter;
    return Births;
}

void FParticleBallModule::Start(FParticleRange& New) const
{
    for (int32 Index = 0; Index < New.Count; ++Index)
    {
        // Every part of the ball gets as many: the farther out, the more room there is
        const float Fraction = New.Moment.Random->Fraction();
        const float Away = bSkin ? 1.0f : LMathLibrary::Pow(Fraction, New.Moment.Place.bFlat ? 0.5f : 1.0f / 3.0f);
        const FVector Place = New.Moment.PickWay() * (Radius * Away);
        New.X[Index] += Place.X;
        New.Y[Index] += Place.Y;
        New.Z[Index] += Place.Z;
    }
}

void FParticleBoxModule::Start(FParticleRange& New) const
{
    for (int32 Index = 0; Index < New.Count; ++Index)
    {
        New.X[Index] += New.Moment.Random->FloatInRange(-0.5f, 0.5f) * Size.X;
        New.Y[Index] += New.Moment.Random->FloatInRange(-0.5f, 0.5f) * Size.Y;
        New.Z[Index] += New.Moment.Random->FloatInRange(-0.5f, 0.5f) * Size.Z;
    }
}

void FParticleRingModule::Start(FParticleRange& New) const
{
    for (int32 Index = 0; Index < New.Count; ++Index)
    {
        const float Angle = New.Moment.Random->FloatInRange(0.0f, 2.0f * LMathLibrary::Pi);
        const float Away = Radius + New.Moment.Random->FloatInRange(-0.5f, 0.5f) * Width;
        float& Across = New.Moment.Place.bFlat ? New.Z[Index] : New.X[Index];
        Across += LMathLibrary::Sin(Angle) * Away;
        New.Y[Index] += LMathLibrary::Cos(Angle) * Away;
    }
}

void FParticleLifeModule::Start(FParticleRange& New) const
{
    Seconds.Fill(New.Moment, New.Life, New.Count);
}

void FParticleSpeedModule::Start(FParticleRange& New) const
{
    for (int32 Index = 0; Index < New.Count; ++Index)
    {
        const FVector Away = FVector(New.X[Index], New.Y[Index], New.Z[Index]).GetSafeNormal();
        const bool bOutward = Way == EParticleWay::Outward;
        const FVector Goes = !bOutward ? New.Moment.PickWay(Direction, Spread) : Away.IsNearlyZero() ? New.Moment.PickWay() : Away;
        const float Fast = Speed.Get(New.Moment, New.Moment.Random->Fraction());
        New.SpeedX[Index] += Goes.X * Fast;
        New.SpeedY[Index] += Goes.Y * Fast;
        New.SpeedZ[Index] += Goes.Z * Fast;
    }
}

void FParticleSizeModule::Start(FParticleRange& New) const
{
    Size.Fill(New.Moment, New.Size, New.Count);
}

void FParticleColorModule::Start(FParticleRange& New) const
{
    for (int32 Index = 0; Index < New.Count; ++Index)
    {
        New.StartColor[Index] = FColor::Lerp(From, To, New.Moment.Random->Fraction()).GetPacked();
    }
}

void FParticleTurnModule::Start(FParticleRange& New) const
{
    static constexpr float TurnsPerDegree = 1.0f / 360.0f;
    Angle.Fill(New.Moment, New.Turn, New.Count);
    Spin.Fill(New.Moment, New.Spin, New.Count);
    for (int32 Index = 0; Index < New.Count; ++Index)
    {
        New.Turn[Index] *= TurnsPerDegree;
        New.Spin[Index] *= TurnsPerDegree;
    }
}

void FParticleGravityModule::Move(FParticleRange& Range) const
{
    const FVector Gained = Range.Moment.Fall * (Share * Range.Moment.DeltaTime);
    for (int32 Index = 0; Index < Range.Count; ++Index)
    {
        Range.SpeedX[Index] += Gained.X;
        Range.SpeedY[Index] += Gained.Y;
        Range.SpeedZ[Index] += Gained.Z;
    }
}

void FParticleWindModule::Move(FParticleRange& Range) const
{
    const FVector Air = Range.Moment.Wind * Share;
    const float Taken = 1.0f - LMathLibrary::Exp(-Grip * Range.Moment.DeltaTime);
    for (int32 Index = 0; Index < Range.Count; ++Index)
    {
        Range.SpeedX[Index] += (Air.X - Range.SpeedX[Index]) * Taken;
        Range.SpeedY[Index] += (Air.Y - Range.SpeedY[Index]) * Taken;
        Range.SpeedZ[Index] += (Air.Z - Range.SpeedZ[Index]) * Taken;
    }
}

void FParticleDragModule::Move(FParticleRange& Range) const
{
    const float Kept = LMathLibrary::Exp(-Strength * Range.Moment.DeltaTime);
    for (int32 Index = 0; Index < Range.Count; ++Index)
    {
        Range.SpeedX[Index] *= Kept;
        Range.SpeedY[Index] *= Kept;
        Range.SpeedZ[Index] *= Kept;
    }
}

// The sine of Turns whole turns, with an error below 0.002, in steps that the processor can do for several at once
static float SinTurns(float Turns)
{
    float Left = Turns - static_cast<float>(static_cast<int32>(Turns));
    Left = Left > 0.5f ? Left - 1.0f : Left;
    Left = Left < -0.5f ? Left + 1.0f : Left;
    const float Rough = Left * 8.0f - Left * LMathLibrary::Abs(Left) * 16.0f;
    return Rough * 0.775f + Rough * LMathLibrary::Abs(Rough) * 0.225f;
}

void FParticleTurbulenceModule::Move(FParticleRange& Range) const
{
    // Two sizes of swirls that never gather particles in one spot: what flows in anywhere also flows out
    static constexpr float Quarter = 0.25f;
    const float Large = 1.0f / LMathLibrary::Max(Size, 1.0f);
    const float Small = Large * 2.7f;
    const float Drift = Range.Moment.Total * Pace * 0.3f;
    const float Gained = Strength * Range.Moment.DeltaTime * 0.6f;
    for (int32 Index = 0; Index < Range.Count; ++Index)
    {
        const float X = Range.X[Index];
        const float Y = Range.Y[Index];
        const float Z = Range.Z[Index];
        const float LargeX = X * Large + Drift;
        const float LargeY = Y * Large - Drift * 0.7f;
        const float LargeZ = Z * Large + Drift * 0.4f;
        const float SmallX = Y * Small - Drift * 1.3f;
        const float SmallY = Z * Small + Drift;
        const float SmallZ = X * Small - Drift * 0.9f;
        Range.SpeedX[Index] += Gained * (SinTurns(LargeZ) + SinTurns(LargeY + Quarter) + 0.5f * (SinTurns(SmallY) + SinTurns(SmallX + Quarter)));
        Range.SpeedY[Index] += Gained * (SinTurns(LargeX) + SinTurns(LargeZ + Quarter) + 0.5f * (SinTurns(SmallZ) + SinTurns(SmallY + Quarter)));
        Range.SpeedZ[Index] += Gained * (SinTurns(LargeY) + SinTurns(LargeX + Quarter) + 0.5f * (SinTurns(SmallX) + SinTurns(SmallZ + Quarter)));
    }
}

void FParticlePullModule::Move(FParticleRange& Range) const
{
    // Within this distance the pull gets weaker, so that particles do not shoot through the point
    static constexpr float Near = 20.0f;
    const FParticlePlace& Place = Range.Moment.Place;
    const FVector Middle = Place.ToWorld(Point);
    const FVector Axis = (Place.bFlat ? Place.Forward : Place.Up).GetSafeNormal();
    const float Pulled = Strength * Range.Moment.DeltaTime;
    const float Turned = Swirl * Range.Moment.DeltaTime;
    for (int32 Index = 0; Index < Range.Count; ++Index)
    {
        const FVector Way = Middle - FVector(Range.X[Index], Range.Y[Index], Range.Z[Index]);
        const FVector Toward = Way * (1.0f / LMathLibrary::Max(Way.Length(), Near));
        const FVector Gained = Toward * Pulled + FVector::CrossProduct(Axis, Toward) * Turned;
        Range.SpeedX[Index] += Gained.X;
        Range.SpeedY[Index] += Gained.Y;
        Range.SpeedZ[Index] += Gained.Z;
    }
}

// The speed up to which a particle that touches something lies down on it: more than it falls in one step, else it would never rest
static float GetRestSpeed(const FParticleMoment& Moment)
{
    static constexpr float Slowest = 5.0f;
    return LMathLibrary::Max(Moment.Fall.Length() * Moment.DeltaTime * 1.5f, Slowest);
}

void FParticleGroundModule::Move(FParticleRange& Range) const
{
    // One that is below already, as after a long step, comes back up at this many times its depth in a second
    static constexpr float ComesBack = 10.0f;
    const FParticlePlace& Place = Range.Moment.Place;
    const FVector Up = Place.Up.GetSafeNormal();
    const float Ground = FVector::DotProduct(Place.ToWorld(FVector(0.0f, 0.0f, Height)), Up);
    const float DeltaTime = Range.Moment.DeltaTime;
    const float Kept = 1.0f - Friction;

    // One that lies there touches the ground in every step, which is no news
    TArray<int32> Landed;
    const float Rests = GetRestSpeed(Range.Moment);
    for (int32 Index = 0; Range.Hits != nullptr && Index < Range.Count; ++Index)
    {
        const float Above = Range.X[Index] * Up.X + Range.Y[Index] * Up.Y + Range.Z[Index] * Up.Z - Ground;
        const float Rising = Range.SpeedX[Index] * Up.X + Range.SpeedY[Index] * Up.Y + Range.SpeedZ[Index] * Up.Z;
        if (Rising < -Rests && Above + Rising * DeltaTime < 0.0f)
        {
            Landed.Add(Index);
        }
    }
    for (int32 Index = 0; Index < Range.Count; ++Index)
    {
        const float Above = Range.X[Index] * Up.X + Range.Y[Index] * Up.Y + Range.Z[Index] * Up.Z - Ground;
        const float Rising = Range.SpeedX[Index] * Up.X + Range.SpeedY[Index] * Up.Y + Range.SpeedZ[Index] * Up.Z;
        const bool bHits = Rising < 0.0f && Above + Rising * DeltaTime < 0.0f;
        const float After = bHits ? LMathLibrary::Max(-Rising * Bounce, -Above * ComesBack) : Rising;
        const float Along = bHits ? Kept : 1.0f;
        Range.SpeedX[Index] = (Range.SpeedX[Index] - Up.X * Rising) * Along + Up.X * After;
        Range.SpeedY[Index] = (Range.SpeedY[Index] - Up.Y * Rising) * Along + Up.Y * After;
        Range.SpeedZ[Index] = (Range.SpeedZ[Index] - Up.Z * Rising) * Along + Up.Z * After;
    }
    for (const int32 Index : Landed)
    {
        const FVector At = FVector(Range.X[Index], Range.Y[Index], Range.Z[Index]);
        Range.TellHit(Index, At + Up * (Ground - FVector::DotProduct(At, Up)));
    }
}

void FParticleCollideModule::Move(FParticleRange& Range) const
{
    // How long ahead one looks for something in its way, and how often one that lies still looks whether the ground is still there, in
    // seconds. So most particles ask nothing in most steps
    static constexpr float LooksAhead = 0.1f;
    static constexpr float LiesFor = 0.25f;
    const FParticleScene* const Scene = Range.Moment.Scene;
    const float DeltaTime = Range.Moment.DeltaTime;
    if (Scene == nullptr || DeltaTime <= 0.0f)
    {
        return;
    }
    const FVector Fall = Range.Moment.Fall;
    const FVector Down = Fall.GetSafeNormal();
    const float Rests = GetRestSpeed(Range.Moment);

    // Its lowest point is what touches, so one ray is enough and none gets through a wall
    const auto GetLowest = [&Range, &Down, this](int32 Index) { return Down * (Range.Size[Index] * 0.5f * Radius); };
    const auto GetSpeed = [&Range](int32 Index) { return FVector(Range.SpeedX[Index], Range.SpeedY[Index], Range.SpeedZ[Index]); };
    const auto GetPlace = [&Range](int32 Index) { return FVector(Range.X[Index], Range.Y[Index], Range.Z[Index]); };
    const auto IsDue = [&Range, &GetSpeed, Rests, DeltaTime](int32 Index)
    {
        const FParticleWay& Way = Range.Way[Index];
        const FVector Speed = GetSpeed(Index);
        const float Lived = Range.Age[Index] * Range.Life[Index];
        return Way.bRests ? Lived >= Way.Until || FVector::DotProduct(Speed, Speed) > Rests * Rests : Lived + DeltaTime >= Way.Until;
    };
    bool bAnyDue = false;
    FVector Min = FVector::One() * 1.0e30f;
    FVector Max = FVector::One() * -1.0e30f;
    for (int32 Index = 0; Index < Range.Count; ++Index)
    {
        const FParticleWay& Way = Range.Way[Index];
        if (!IsDue(Index))
        {
            // The ground holds what lies on it
            const float Kept = Way.bRests ? 0.0f : 1.0f;
            Range.SpeedX[Index] *= Kept;
            Range.SpeedY[Index] *= Kept;
            Range.SpeedZ[Index] *= Kept;
            continue;
        }
        bAnyDue = true;
        const FVector Speed = GetSpeed(Index);
        const FVector Lowest = GetLowest(Index);
        const FVector To = GetPlace(Index) + Speed * (DeltaTime * Range.Pace[Index]);
        const FVector Later = To + Speed * (LooksAhead * Range.Pace[Index]) + Fall * (LooksAhead * LooksAhead * 0.5f);
        Min = FVector::Min(Min, FVector::Min(Way.Place, FVector::Min(To, Later)) - Lowest.GetAbs());
        Max = FVector::Max(Max, FVector::Max(Way.Place, FVector::Max(To, Later)) + Lowest.GetAbs());
    }
    if (!bAnyDue)
    {
        return;
    }

    // Often nothing is near any of them
    const bool bClear = Scene->IsClear(Min, Max);
    for (int32 Index = 0; Index < Range.Count; ++Index)
    {
        if (!IsDue(Index))
        {
            continue;
        }
        FParticleWay& Way = Range.Way[Index];
        const FVector Lowest = GetLowest(Index);
        const FVector Speed = GetSpeed(Index);
        const float Passed = DeltaTime * Range.Pace[Index];
        const FVector To = GetPlace(Index) + Speed * Passed;
        const float Lived = Range.Age[Index] * Range.Life[Index] + DeltaTime;
        FParticleHit Hit;
        if (!bClear && Scene->Cast(Way.Place + Lowest, To + Lowest, Hit))
        {
            // The part of this step that is left once it is there
            const float Left = (To - Way.Place).Length() * (1.0f - Hit.Share);
            Meet(Range, Index, Hit, LMathLibrary::Min(Left / LMathLibrary::Max(Speed.Length(), 1.0e-3f), Passed));
            Way.Place = GetPlace(Index);
            Way.Until = Way.bRests ? Lived + LiesFor * (0.5f + Range.Random[Index]) : 0.0f;
            continue;
        }
        Way.Place = To;
        Way.bRests = false;
        const FVector Later = To + Speed * (LooksAhead * Range.Pace[Index]) + Fall * (LooksAhead * LooksAhead * 0.5f);
        const float Free = !bClear && Scene->Cast(To + Lowest, Later + Lowest, Hit) ? Hit.Share : 1.0f;
        Way.Until = Lived + Free * LooksAhead;
    }
}

void FParticleCollideModule::Meet(FParticleRange& Range, int32 Index, const FParticleHit& Hit, float Passed) const
{
    // How far from a surface it stops, in centimeters, so that its next step does not start behind it
    static constexpr float Gap = 0.05f;
    const FVector Down = Range.Moment.Fall.GetSafeNormal();
    const FVector Speed = FVector(Range.SpeedX[Index], Range.SpeedY[Index], Range.SpeedZ[Index]);
    const float Into = LMathLibrary::Max(-FVector::DotProduct(Speed, Hit.Normal), 0.0f);
    const bool bLies = Into <= GetRestSpeed(Range.Moment);
    const float Back = bLies ? 0.0f : Into * Bounce;

    // The surface slows it along its way by as much as it presses on it
    const FVector Along = Speed + Hit.Normal * Into;
    const float Slide = Along.Length();
    const float Kept = LMathLibrary::Max(1.0f - Friction * (Into + Back) / LMathLibrary::Max(Slide, 1.0e-3f), 0.0f);
    const FVector After = Along * Kept + Hit.Normal * Back;

    // It goes on for the rest of the step, and off a wall by as much as it is wide, unless that is into something else
    const float Reach = Range.Size[Index] * 0.5f * Radius;
    const float Off = bLies ? 0.0f : Reach * (1.0f - LMathLibrary::Abs(FVector::DotProduct(Down, Hit.Normal)));
    const FVector Start = Hit.Point + Hit.Normal * Gap;
    FVector End = Start + After * Passed + Hit.Normal * Off;
    if (FParticleHit Next; Range.Moment.Scene->Cast(Start, End, Next))
    {
        End = Next.Point + Next.Normal * Gap;
    }
    const FVector At = End - Down * Reach;
    Range.X[Index] = At.X;
    Range.Y[Index] = At.Y;
    Range.Z[Index] = At.Z;
    Range.SpeedX[Index] = After.X;
    Range.SpeedY[Index] = After.Y;
    Range.SpeedZ[Index] = After.Z;
    Range.Pace[Index] = 0.0f;
    Range.Spin[Index] *= bLies ? 0.0f : 1.0f - Friction;
    Range.Up[Index] = Hit.Normal;
    Range.Way[Index].bRests = bLies && Slide * Kept <= 0.0f;
    if (!bLies || bGoes)
    {
        Range.TellHit(Index, Start);
    }
    Range.Age[Index] = bGoes ? 1.0f : Range.Age[Index];
}

FParticleSource FParticleAfterModule::GetSource() const
{
    FParticleSource Source;
    Source.Emitter = Emitter;
    Source.When = When;
    Source.Count = &Count;
    Source.Speed = Speed;
    Source.bColor = bColor;
    return Source;
}

void FParticleSizeOverLifeModule::Show(FParticleRange& Range) const
{
    const TParticleTable<1> Table([this](float Time, float* Out) { Out[0] = Size.Evaluate(Time); });
    Table.MultiplyInto(Range.Age, {Range.ShownSize}, Range.Count);
}

FParticleColorOverLifeModule::FParticleColorOverLifeModule()
{
    FParticleGradientKey Key;
    Colors.Keys.Add(Key);
    Key.Time = 1.0f;
    Key.Color = Key.Color.WithAlpha(0);
    Colors.Keys.Add(Key);
}

void FParticleColorOverLifeModule::Show(FParticleRange& Range) const
{
    static constexpr float Whole = 1.0f / 255.0f;
    const TParticleTable<4> Table([this](float Time, float* Out)
    {
        const FColor Color = Colors.Get(Time);
        Out[0] = static_cast<float>(Color.R) * Whole;
        Out[1] = static_cast<float>(Color.G) * Whole;
        Out[2] = static_cast<float>(Color.B) * Whole;
        Out[3] = static_cast<float>(Color.A) * Whole;
    });
    Table.MultiplyInto(Range.Age, {Range.Red, Range.Green, Range.Blue, Range.Alpha}, Range.Count);
}

void FParticleSpeedOverLifeModule::Move(FParticleRange& Range) const
{
    const TParticleTable<1> Table([this](float Time, float* Out) { Out[0] = Speed.Evaluate(Time); });
    Table.MultiplyInto(Range.Age, {Range.Pace}, Range.Count);
}
