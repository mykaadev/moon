#include "Particles/Libraries/LParticleStepsLibrary.h"

#include "Particles/Types/FParticleNumber.h"

#include <algorithm>

// The shortest life of a particle, in seconds
static constexpr float ShortestLife = 0.01f;

FParticleMoment LParticleStepsLibrary::MakeMoment(const FEffectRun& Effect, const FParticleEmitter& Emitter, FEmitterRun& Run, float DeltaTime)
{
    FParticleMoment Moment;
    Moment.DeltaTime = DeltaTime;
    Moment.Duration = LMathLibrary::Max(Emitter.Duration, 0.01f);
    Moment.bLoops = Emitter.bLoops;
    Moment.Time = Run.Time - Emitter.Delay;
    Moment.Total = LMathLibrary::Max(Moment.Time, 0.0f);
    if (Emitter.bLoops && Moment.Time > 0.0f)
    {
        Moment.Time = LMathLibrary::Wrap(Moment.Time, Moment.Duration);
    }
    Moment.Place = Effect.Place;
    Moment.Before = Effect.Before;
    Moment.Fall = Effect.Fall;
    Moment.Wind = Effect.Wind;
    Moment.Scene = Effect.Scene;
    Moment.Values = Effect.Taken;
    Moment.Random = &Run.Random;
    return Moment;
}

FParticleRange LParticleStepsLibrary::MakeRange(FEmitterRun& Run, const FParticleMoment& Moment, int32 First, int32 Count)
{
    FParticleRange Range = FParticleRange(Moment);
    Range.Count = Count;
    float* const Numbers = Run.Numbers.GetData();
    float** const Arrays[FEmitterRun::NumbersEach] = {&Range.Age, &Range.Life, &Range.X, &Range.Y, &Range.Z, &Range.SpeedX, &Range.SpeedY,
        &Range.SpeedZ, &Range.Size, &Range.Turn, &Range.Spin, &Range.Random};
    for (int32 Kind = 0; Kind < FEmitterRun::NumbersEach; ++Kind)
    {
        *Arrays[Kind] = Numbers + Kind * Run.Room + First;
    }
    Range.StartColor = Run.Colors.GetData() + First;
    Range.Up = Run.Ups.GetData() + First;
    Range.Id = Run.Ids.GetData() + First;
    Range.Owner = Run.Owners.GetData() + First;
    Range.Way = Run.Ways.GetData() + First;
    return Range;
}

void LParticleStepsLibrary::Reserve(FEmitterRun& Run, int32 Count)
{
    if (Count <= Run.Room)
    {
        return;
    }
    const int32 Room = LMathLibrary::Max(Count, LMathLibrary::Max(Run.Room * 2, 16));
    TArray<float> Numbers;
    Numbers.SetNum(Room * FEmitterRun::NumbersEach);
    for (int32 Kind = 0; Kind < FEmitterRun::NumbersEach; ++Kind)
    {
        for (int32 Index = 0; Index < Run.Count; ++Index)
        {
            Numbers[Kind * Room + Index] = Run.Numbers[Kind * Run.Room + Index];
        }
    }
    Run.Numbers = MoveTemp(Numbers);
    Run.Colors.SetNum(Room);
    Run.Ups.SetNum(Room);
    Run.Ids.SetNum(Room);
    Run.Owners.SetNum(Room);
    Run.Ways.SetNum(Room);
    Run.Lengths.SetNum(Room);
    Run.Room = Room;
}

void LParticleStepsLibrary::Copy(FEmitterRun& Run, int32 From, int32 To, int32 Count)
{
    const auto CopyEach = [From, To, Count](auto* Each) { std::copy_n(Each + From, Count, Each + To); };
    for (int32 Kind = 0; Kind < FEmitterRun::NumbersEach; ++Kind)
    {
        CopyEach(Run.Numbers.GetData() + Kind * Run.Room);
    }
    CopyEach(Run.Colors.GetData());
    CopyEach(Run.Ups.GetData());
    CopyEach(Run.Ids.GetData());
    CopyEach(Run.Owners.GetData());
    CopyEach(Run.Ways.GetData());
    CopyEach(Run.Lengths.GetData());
}

int32 LParticleStepsLibrary::FindEmitter(const FEffect& Effect, FStringView Name)
{
    return Name.IsEmpty() ? IndexNone : Effect.Emitters.IndexOfByPredicate([Name](const FParticleEmitter& Emitter) { return Emitter.Name == Name; });
}

int32 LParticleStepsLibrary::FindFollowed(const FEffect& Effect, const FParticleEmitter& Emitter)
{
    for (const TAnyOf<FParticleModule>& Each : Emitter.Modules)
    {
        const FParticleModule* const Module = Each.Get();
        const FParticleSource Source = Module != nullptr && Module->bOn ? Module->GetSource() : FParticleSource();
        if (Source.When == EParticleEvent::Lives && !Source.Emitter.IsEmpty())
        {
            return FindEmitter(Effect, Source.Emitter);
        }
    }
    return IndexNone;
}

void LParticleStepsLibrary::Listen(const FEffect& Effect, FEffectRun& Run, float DeltaTime)
{
    // While the clock stands still nothing is told, so nothing is told twice or lost
    for (FEmitterRun& Each : Run.Emitters)
    {
        Each.Heard = 0;
        Each.Told.SetNum(0);
    }
    if (DeltaTime <= 0.0f)
    {
        return;
    }
    for (const FParticleEmitter& Emitter : Effect.Emitters)
    {
        for (const TAnyOf<FParticleModule>& Each : Emitter.Modules)
        {
            const FParticleModule* const Module = Each.Get();
            const FParticleSource Source = Module != nullptr && Module->bOn && Emitter.bOn ? Module->GetSource() : FParticleSource();
            if (const int32 From = FindEmitter(Effect, Source.Emitter); From != IndexNone)
            {
                Run.Emitters[From].Heard |= 1u << static_cast<uint32>(Source.When);
            }
        }
    }
    for (FEmitterRun& Each : Run.Emitters)
    {
        Swap(Each.Happened, Each.Told);
        Each.Happened.SetNum(0);
        const bool bGoes = (Each.Heard & (1u << static_cast<uint32>(EParticleEvent::Goes))) != 0;
        const bool bLives = (Each.Heard & (1u << static_cast<uint32>(EParticleEvent::Lives))) != 0;
        if (!bGoes && !bLives)
        {
            continue;
        }
        const FParticleMoment Moment;
        const FParticleRange All = MakeRange(Each, Moment, 0, Each.Count);
        for (int32 Index = 0; Index < All.Count; ++Index)
        {
            const bool bOver = All.Age[Index] >= 1.0f;
            if (bOver ? bGoes : bLives)
            {
                Each.Told.Add(All.MakeEvent(Index, bOver ? EParticleEvent::Goes : EParticleEvent::Lives));
            }
        }
    }
}

void LParticleStepsLibrary::Begin(const FEffect& Effect, FEffectRun& Effects, int32 Index, FParticleMoment& Moment)
{
    const FParticleEmitter& Emitter = Effect.Emitters[Index];
    FEmitterRun& Run = Effects.Emitters[Index];
    LetGo(Emitter, Run, Moment);

    // New ones appear only in the part of the step in which the emitter runs. While the clock stands still nothing does, not even a
    // random number is drawn, so an effect is the same however long the assets of its scene take to load
    const float DeltaTime = Moment.DeltaTime;
    const float End = Run.Time - Emitter.Delay + DeltaTime;
    Run.Time += DeltaTime;
    Run.bAppears = false;
    const bool bEnds = Effects.bStopped || (!Emitter.bLoops && Moment.Time >= Moment.Duration) || Emitter.WaitsForOthers();
    if (Emitter.bOn && DeltaTime > 0.0f)
    {
        if (!bEnds && End > 0.0f)
        {
            AddOwn(Emitter, Run, Moment, LMathLibrary::Min(DeltaTime, End));
        }

        // Those that come from others do also after the effect was stopped: drops in the air still splash
        for (const TAnyOf<FParticleModule>& Each : Emitter.Modules)
        {
            const FParticleModule* const Module = Each.Get();
            const FParticleSource Source = Module != nullptr && Module->bOn ? Module->GetSource() : FParticleSource();
            if (const int32 From = FindEmitter(Effect, Source.Emitter); From != IndexNone)
            {
                AddAfter(Emitter, Run, Moment, Source, Effects.Emitters[From]);
            }
        }
    }
    Run.bOver = bEnds && Run.Count == 0;
}

void LParticleStepsLibrary::LetGo(const FParticleEmitter& Emitter, FEmitterRun& Run, const FParticleMoment& Moment)
{
    if (Moment.DeltaTime > 0.0f && Emitter.Look.IsSet() && Emitter.Look.Get()->GetBand().IsSet())
    {
        LetGoInOrder(Run);
    }
    else if (Moment.DeltaTime > 0.0f)
    {
        // Most groups lose none in a step, which is told for a whole group at once
        static constexpr int32 Together = 32;
        const float* const Ages = Run.Numbers.GetData();
        for (int32 First = 0; First < Run.Count; First += Together)
        {
            int32 Going = 0;
            for (int32 Index = First; Index < LMathLibrary::Min(First + Together, Run.Count); ++Index)
            {
                Going += Ages[Index] >= 1.0f ? 1 : 0;
            }

            // The last one takes the place of one that goes, which is little work
            for (int32 Index = First; Going > 0 && Index < LMathLibrary::Min(First + Together, Run.Count); ++Index)
            {
                while (Index < Run.Count && Ages[Index] >= 1.0f)
                {
                    Copy(Run, --Run.Count, Index, 1);
                }
            }
        }
    }
    Run.Older = Run.Count;
    if (Emitter.bFollows && !(Moment.Place == Moment.Before))
    {
        const FParticleRange All = MakeRange(Run, Moment, 0, Run.Count);
        for (int32 Index = 0; Index < All.Count; ++Index)
        {
            const FVector Place = Moment.Place.ToWorld(Moment.Before.DirectionToLocal(FVector(All.X[Index], All.Y[Index], All.Z[Index]) - Moment.Before.Location));
            const FVector Speed = Moment.Place.DirectionToWorld(Moment.Before.DirectionToLocal(FVector(All.SpeedX[Index], All.SpeedY[Index], All.SpeedZ[Index])));
            All.X[Index] = Place.X;
            All.Y[Index] = Place.Y;
            All.Z[Index] = Place.Z;
            All.SpeedX[Index] = Speed.X;
            All.SpeedY[Index] = Speed.Y;
            All.SpeedZ[Index] = Speed.Z;
            All.Up[Index] = Moment.Place.DirectionToWorld(Moment.Before.DirectionToLocal(All.Up[Index])).GetSafeNormal();
        }
    }
}

void LParticleStepsLibrary::LetGoInOrder(FEmitterRun& Run)
{
    const float* const Ages = Run.Numbers.GetData();
    int32 Kept = 0;
    for (int32 Index = 0; Index < Run.Count;)
    {
        // Those that stay and follow each other move together
        const int32 First = Index;
        while (Index < Run.Count && Ages[Index] < 1.0f)
        {
            ++Index;
        }
        if (Kept != First && Index != First)
        {
            Copy(Run, First, Kept, Index - First);
        }
        Kept += Index - First;
        while (Index < Run.Count && Ages[Index] >= 1.0f)
        {
            ++Index;
        }
    }
    Run.Count = Kept;
}

void LParticleStepsLibrary::AddOwn(const FParticleEmitter& Emitter, FEmitterRun& Run, FParticleMoment& Moment, float Left)
{
    Run.bAppears = true;
    const float Asked = Moment.Time;
    const float DeltaTime = Moment.DeltaTime;
    Moment.Time = LMathLibrary::Max(Asked, 0.0f);
    Moment.DeltaTime = Left;
    if (!Emitter.bLoops)
    {
        Moment.DeltaTime = LMathLibrary::Min(Moment.DeltaTime, Moment.Duration - Moment.Time);
    }
    Run.Parts.SetNum(Emitter.Modules.Num(), 0.0f);
    for (int32 Index = 0; Index < Emitter.Modules.Num(); ++Index)
    {
        const FParticleModule* const Module = Emitter.Modules[Index].Get();
        if (Module == nullptr || !Module->bOn || Module->GetGroup() != EParticleGroup::Appear)
        {
            continue;
        }
        const FParticleBirths Births = Module->Appear(Moment);
        const float Wanted = Run.Parts[Index] + LMathLibrary::Max(Births.Count, 0.0f);
        const int32 Whole = static_cast<int32>(LMathLibrary::Min(Wanted, static_cast<float>(Emitter.Most)));
        Run.Parts[Index] = Wanted - LMathLibrary::Floor(Wanted);
        Add(Emitter, Run, Moment, LMathLibrary::Min(Whole, Emitter.Most - Run.Count), Births.bAtOnce);
    }
    Moment.Time = Asked;
    Moment.DeltaTime = DeltaTime;
}

FParticleRange LParticleStepsLibrary::Make(const FParticleEmitter& Emitter, FEmitterRun& Run, const FParticleMoment& Moment, int32 Count)
{
    Reserve(Run, Run.Count + Count);
    FParticleRange New = MakeRange(Run, Moment, Run.Count, Count);
    Run.Count += Count;
    for (float* const Zero : {New.Age, New.X, New.Y, New.Z, New.SpeedX, New.SpeedY, New.SpeedZ, New.Turn, New.Spin})
    {
        std::fill_n(Zero, Count, 0.0f);
    }
    std::fill_n(New.Up, Count, Moment.Place.GetFlatFacing());
    for (int32 Index = 0; Index < Count; ++Index)
    {
        New.Life[Index] = 1.0f;
        New.Size[Index] = 10.0f;
        New.Random[Index] = Run.Random.Fraction();
        New.StartColor[Index] = 0xFFFFFFFF;
        New.Id[Index] = ++Run.LastId;
        New.Owner[Index] = Run.Strand;
        Run.Lengths[Run.Count - Count + Index] = -1.0f;
    }

    // Where they appear comes first, as the way they go can depend on it
    for (const EParticleGroup Group : {EParticleGroup::Shape, EParticleGroup::Start})
    {
        for (const TAnyOf<FParticleModule>& Each : Emitter.Modules)
        {
            if (const FParticleModule* const Module = Each.Get(); Module != nullptr && Module->bOn && Module->GetGroup() == Group)
            {
                Module->Start(New);
            }
        }
    }
    return New;
}

void LParticleStepsLibrary::Place(FParticleRange& New, int32 Index, const FParticlePlace& Place, const FVector& Speed, float Passed)
{
    const FVector Whole = Place.DirectionToWorld(FVector(New.SpeedX[Index], New.SpeedY[Index], New.SpeedZ[Index])) + Speed;
    const FVector Start = Place.ToWorld(FVector(New.X[Index], New.Y[Index], New.Z[Index]));
    const FVector At = Start + Whole * Passed;
    New.Way[Index] = FParticleWay();
    New.Way[Index].Place = Start;
    New.X[Index] = At.X;
    New.Y[Index] = At.Y;
    New.Z[Index] = At.Z;
    New.SpeedX[Index] = Whole.X;
    New.SpeedY[Index] = Whole.Y;
    New.SpeedZ[Index] = Whole.Z;
    New.Size[Index] *= Place.GetScale();
    New.Life[Index] = LMathLibrary::Max(New.Life[Index], ShortestLife);
    New.Age[Index] = Passed / New.Life[Index];
    New.Turn[Index] += New.Spin[Index] * Passed;
}

void LParticleStepsLibrary::Add(const FParticleEmitter& Emitter, FEmitterRun& Run, const FParticleMoment& Moment, int32 Count, bool bAtOnce)
{
    if (Count <= 0)
    {
        return;
    }

    // Each at its own moment of the step, so that a fast effect leaves a trail without gaps
    FParticleRange New = Make(Emitter, Run, Moment, Count);
    const FVector Moved = Emitter.bFollows ? FVector() : Moment.Place.Location - Moment.Before.Location;
    FParticlePlace At = Moment.Place;
    for (int32 Index = 0; Index < Count; ++Index)
    {
        const float Left = bAtOnce ? 0.0f : 1.0f - (static_cast<float>(Index) + 0.5f) / static_cast<float>(Count);
        At.Location = Moment.Place.Location - Moved * Left;
        Place(New, Index, At, FVector(), Left * Moment.DeltaTime);
    }
    TellNew(Run, New);
}

void LParticleStepsLibrary::AddAfter(const FParticleEmitter& Emitter, FEmitterRun& Run, const FParticleMoment& Moment, const FParticleSource& Source, const FEmitterRun& From)
{
    // One that lives has some at even times of its life, whatever the steps are; each has its own start, so that they do not all come
    // in the same moment
    const float DeltaTime = Moment.DeltaTime;
    TArray<FSeed> Seeds;
    for (const FParticleEvent& Event : From.Told)
    {
        if (Event.What != Source.When)
        {
            continue;
        }
        FSeed Seed;
        Seed.Event = &Event;
        const bool bLives = Event.What == EParticleEvent::Lives;
        const float Count = LMathLibrary::Max(Source.Count->Get(Moment, bLives ? Event.Random : Moment.Random->Fraction()), 0.0f);
        const float Before = bLives ? Event.Seconds * Count + Event.Random : 0.0f;
        const float After = bLives ? Before + DeltaTime * Count : Count + Moment.Random->Fraction();
        const int32 Room = Emitter.Most - Run.Count - Seeds.Num();
        const int32 Whole = static_cast<int32>(LMathLibrary::Min(LMathLibrary::Floor(After) - LMathLibrary::Floor(Before), static_cast<float>(Room)));
        for (int32 Index = 0; Index < Whole; ++Index)
        {
            Seed.Passed = bLives ? (After - LMathLibrary::Floor(Before) - 1.0f - static_cast<float>(Index)) / Count : 0.0f;
            Seeds.Add(Seed);
        }
    }
    if (Seeds.IsEmpty())
    {
        return;
    }
    FParticleRange New = Make(Emitter, Run, Moment, Seeds.Num());
    for (int32 Index = 0; Index < Seeds.Num(); ++Index)
    {
        // The other particle goes on in this step, so that a trail begins where it is and not where it was
        const FSeed& Seed = Seeds[Index];
        const FParticleEvent& Event = *Seed.Event;
        const bool bHits = Event.What == EParticleEvent::Hits;
        FParticlePlace At = bHits ? TurnUp(Moment.Place, Event.Up) : Moment.Place;
        At.Location = Event.What == EParticleEvent::Lives ? Event.Place + Event.Speed * (DeltaTime - Seed.Passed) : Event.Place;
        Place(New, Index, At, Event.Speed * Source.Speed, Seed.Passed);
        New.Up[Index] = bHits ? Event.Up : New.Up[Index];
        New.Owner[Index] = Event.Id;
        if (Source.bColor)
        {
            uint32 Color = 0;
            for (uint32 Shift = 0; Shift < 32; Shift += 8)
            {
                Color |= (((New.StartColor[Index] >> Shift) & 0xFF) * ((Event.Color >> Shift) & 0xFF) + 127) / 255 << Shift;
            }
            New.StartColor[Index] = Color;
        }
    }
    TellNew(Run, New);
}

FParticlePlace LParticleStepsLibrary::TurnUp(const FParticlePlace& Place, const FVector& Up)
{
    const FVector Before = Place.Up.GetSafeNormal();
    if (Up == Before)
    {
        return Place;
    }

    // Forward stays as well as it can. In a 2D scene it does entirely, as nothing goes along it
    const FVector Forward = Place.Forward.GetSafeNormal();
    const FVector Across = Forward - Up * FVector::DotProduct(Forward, Up);
    const FVector Aside = Before - Up * FVector::DotProduct(Before, Up);
    const FVector NewForward = (Across.Length() > 0.1f ? Across : Aside).GetSafeNormal();
    const FVector Right = FVector::CrossProduct(Up, NewForward);
    const float Side = FVector::DotProduct(FVector::CrossProduct(Before, Forward), Place.Right) >= 0.0f ? 1.0f : -1.0f;
    FParticlePlace Turned = Place;
    Turned.Forward = NewForward * Place.Forward.Length();
    Turned.Right = Right * (Side * Place.Right.Length());
    Turned.Up = Up * Place.Up.Length();
    return Turned;
}

void LParticleStepsLibrary::TellNew(FEmitterRun& Run, const FParticleRange& New)
{
    if ((Run.Heard & (1u << static_cast<uint32>(EParticleEvent::Appears))) != 0)
    {
        for (int32 Index = 0; Index < New.Count; ++Index)
        {
            Run.Happened.Add(New.MakeEvent(Index, EParticleEvent::Appears));
        }
    }
}

void LParticleStepsLibrary::Move(const FParticleEmitter& Emitter, FEmitterRun& Run, const FParticleMoment& Moment, int32 First, int32 Count, TArray<FParticleEvent>& OutHits)
{
    alignas(16) float Pace[MostAtOnce];
    std::fill_n(Pace, Count, 1.0f);
    FParticleRange Range = MakeRange(Run, Moment, First, Count);
    Range.Pace = Pace;
    Range.Hits = (Run.Heard & (1u << static_cast<uint32>(EParticleEvent::Hits))) != 0 ? &OutHits : nullptr;
    for (const bool bHits : {false, true})
    {
        for (const TAnyOf<FParticleModule>& Each : Emitter.Modules)
        {
            if (const FParticleModule* const Module = Each.Get(); Module != nullptr && Module->bOn && (Module->GetGroup() == EParticleGroup::Hits) == bHits)
            {
                Module->Move(Range);
            }
        }
    }
    const float DeltaTime = Moment.DeltaTime;
    for (int32 Index = 0; Index < Count; ++Index)
    {
        const float Passed = DeltaTime * Pace[Index];
        Range.X[Index] += Range.SpeedX[Index] * Passed;
        Range.Y[Index] += Range.SpeedY[Index] * Passed;
        Range.Z[Index] += Range.SpeedZ[Index] * Passed;
    }
    for (int32 Index = 0; Index < Count; ++Index)
    {
        Range.Age[Index] += DeltaTime / Range.Life[Index];
        Range.Turn[Index] += Range.Spin[Index] * DeltaTime;
    }
}

void LParticleStepsLibrary::PrepareShown(const FParticleEmitter& Emitter, FEmitterRun& Run)
{
    // An array that nothing holds any more, so that no frame makes a new one for many particles
    Run.Drawn = FRenderParticles();
    Run.Shown = nullptr;
    const TSharedPtr<TArray<FRenderParticle>>* const Free =
        Run.Turns.FindByPredicate([](const TSharedPtr<TArray<FRenderParticle>>& Turn) { return Turn.GetOwnerCount() == 1; });
    Run.Shown = Free != nullptr ? *Free : Run.Turns.Emplace(MakeShared<TArray<FRenderParticle>>());
    Run.Shown->SetNum(Run.Count);
    Run.Drawn.Each = Run.Shown;
    if (const FParticleLook* const Look = Emitter.Look.Get())
    {
        Look->Describe(Run.Drawn);
    }
    if (Run.Drawn.Meshes.IsValid())
    {
        Run.Drawn.Meshes->Emitter = Run.Number;
        Run.Drawn.Meshes->Ids.SetNum(Run.Count);
        std::copy_n(Run.Ids.GetData(), Run.Count, Run.Drawn.Meshes->Ids.GetData());
    }
}

void LParticleStepsLibrary::Show(const FParticleEmitter& Emitter, FEmitterRun& Run, const FParticleMoment& Moment, FColor Tint, int32 First, int32 Count,
    FVector& OutMin, FVector& OutMax)
{
    static constexpr float Whole = 1.0f / 255.0f;
    alignas(16) float Rooms[8][MostAtOnce];
    FVector Facing[MostAtOnce];
    FParticleRange Range = MakeRange(Run, Moment, First, Count);
    Range.ShownSize = Rooms[0];
    Range.Red = Rooms[1];
    Range.Green = Rooms[2];
    Range.Blue = Rooms[3];
    Range.Alpha = Rooms[4];
    Range.Picture = Rooms[5];
    Range.Stretch = Rooms[6];
    Range.ShownTurn = Rooms[7];
    Range.Facing = Facing;
    for (int32 Index = 0; Index < Count; ++Index)
    {
        const uint32 Color = Range.StartColor[Index];
        Range.Red[Index] = static_cast<float>(static_cast<int32>(Color & 0xFF)) * Whole;
        Range.Green[Index] = static_cast<float>(static_cast<int32>((Color >> 8) & 0xFF)) * Whole;
        Range.Blue[Index] = static_cast<float>(static_cast<int32>((Color >> 16) & 0xFF)) * Whole;
        Range.Alpha[Index] = static_cast<float>(static_cast<int32>(Color >> 24)) * Whole;
        Range.ShownSize[Index] = Range.Size[Index];
        Range.Picture[Index] = 0.0f;
        Range.Stretch[Index] = 0.0f;
        Range.ShownTurn[Index] = Range.Turn[Index];
    }
    const bool bFaces = Run.Drawn.bFaces;
    if (bFaces)
    {
        std::copy_n(Range.Up, Count, Facing);
    }
    for (const TAnyOf<FParticleModule>& Each : Emitter.Modules)
    {
        if (const FParticleModule* const Module = Each.Get(); Module != nullptr && Module->bOn)
        {
            Module->Show(Range);
        }
    }
    if (const FParticleLook* const Look = Emitter.Look.Get())
    {
        Look->Show(Range);
    }

    // Into the form that the renderer reads
    const float Tints[4] = {static_cast<float>(Tint.R), static_cast<float>(Tint.G), static_cast<float>(Tint.B), static_cast<float>(Tint.A)};
    alignas(16) uint32 Colors[MostAtOnce];
    for (int32 Index = 0; Index < Count; ++Index)
    {
        const int32 Red = static_cast<int32>(LMathLibrary::Clamp(Range.Red[Index] * Tints[0], 0.0f, 255.0f) + 0.5f);
        const int32 Green = static_cast<int32>(LMathLibrary::Clamp(Range.Green[Index] * Tints[1], 0.0f, 255.0f) + 0.5f);
        const int32 Blue = static_cast<int32>(LMathLibrary::Clamp(Range.Blue[Index] * Tints[2], 0.0f, 255.0f) + 0.5f);
        const int32 Alpha = static_cast<int32>(LMathLibrary::Clamp(Range.Alpha[Index] * Tints[3], 0.0f, 255.0f) + 0.5f);
        Colors[Index] = static_cast<uint32>(Red | (Green << 8) | (Blue << 16)) | (static_cast<uint32>(Alpha) << 24);
    }
    FRenderParticle* const Out = Run.Shown->GetData() + First;
    FVector Min = OutMin;
    FVector Max = OutMax;
    for (int32 Index = 0; Index < Count; ++Index)
    {
        FRenderParticle Particle;
        Particle.Position = FVector(Range.X[Index], Range.Y[Index], Range.Z[Index]);
        Particle.Size = Range.Age[Index] < 1.0f ? LMathLibrary::Max(Range.ShownSize[Index], 0.0f) : 0.0f;
        Particle.Color = Colors[Index];
        Particle.Turn = static_cast<uint16>(static_cast<int32>(Range.ShownTurn[Index] * 65536.0f) & 0xFFFF);
        Particle.Frame = static_cast<uint16>(LMathLibrary::Clamp(Range.Picture[Index], 0.0f, 255.0f) * 256.0f);
        const float Stretch = LMathLibrary::Clamp(Range.Stretch[Index], 0.0f, 255.0f);
        if (Stretch > 0.0f)
        {
            Particle.Stretch = static_cast<uint16>(Stretch * 256.0f);
        }
        if (bFaces || Stretch > 0.0f)
        {
            Particle.SetAlong(bFaces ? Facing[Index] : FVector(Range.SpeedX[Index], Range.SpeedY[Index], Range.SpeedZ[Index]).GetSafeNormal());
        }
        Out[Index] = Particle;
        const float Reach = Particle.Size * (1.0f + Stretch);
        Min = FVector::Min(Min, Particle.Position - FVector::One() * Reach);
        Max = FVector::Max(Max, Particle.Position + FVector::One() * Reach);
    }
    OutMin = Min;
    OutMax = Max;
}

void LParticleStepsLibrary::Step(const FEffect& Effect, FEffectRun& Run, float DeltaTime)
{
    Run.Emitters.SetNum(Effect.Emitters.Num());
    Listen(Effect, Run, DeltaTime);
    for (int32 Index = 0; Index < Effect.Emitters.Num(); ++Index)
    {
        const FParticleEmitter& Emitter = Effect.Emitters[Index];
        FEmitterRun& Each = Run.Emitters[Index];
        FParticleMoment Moment = MakeMoment(Run, Emitter, Each, DeltaTime);
        Begin(Effect, Run, Index, Moment);
        for (int32 First = 0; First < Each.Older; First += MostAtOnce)
        {
            Move(Emitter, Each, Moment, First, LMathLibrary::Min(Each.Older - First, MostAtOnce), Each.Happened);
        }
    }
}
