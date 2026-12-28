#include "Particles/Subsystems/SEffectsSubsystem.h"

#include "Atmosphere/Libraries/LWindsLibrary.h"
#include "Core/Jobs/Objects/MJobSystem.h"
#include "Particles/Components/CEffectComponent.h"
#include "Particles/Libraries/LParticleBandsLibrary.h"
#include "Particles/Libraries/LParticleStepsLibrary.h"
#include "Particles/Types/FEffect.h"
#include "Particles/Types/FEffectRun.h"
#include "Rendering/Libraries/LRenderFramesLibrary.h"
#include "Rendering/Types/RenderingTypes.h"
#include "World/Components/CStaticMeshComponent.h"
#include "World/Components/CTransformComponent.h"
#include "World/DataFiles/Subsystems/SDataLibrarySubsystem.h"
#include "World/Objects/MSession.h"
#include "World/Objects/MWorld.h"
#include "World/Registries/MComponentRegistry.h"

// The longest step that particles take, in seconds; a longer one is cut into several
static constexpr float LongestStep = 0.05f;

// The longest time that particles catch up on after a pause, in seconds
static constexpr float LongestPause = 0.25f;

// The longest time that an effect which nobody saw catches up on when somebody sees it again, in seconds
static constexpr float LongestRest = 3.0f;

// How fast things fall, in centimeters per second squared
static constexpr float Gravity = 980.0f;

// Around an effect without particles, the ball that counts as seen, in centimeters
static constexpr float RoomAround = 200.0f;

// Some particles of an emitter, which one thread works on
struct FParticlePart final
{
    /** The emitter, its step, and the color that its effect multiplies */
    const FParticleEmitter* Emitter = nullptr;
    FEmitterRun* Run = nullptr;
    const FParticleMoment* Moment = nullptr;
    FColor Tint;

    /** The first particle and how many */
    int32 First = 0;
    int32 Count = 0;

    /** Those that hit something, when somebody waits for it */
    TArray<FParticleEvent> Hits;

    /** The box around them */
    FVector Min = FVector::One() * 1.0e30f;
    FVector Max = FVector::One() * -1.0e30f;
};

// True when some of the ball around Middle may be on the picture of View, whatever the shape of the picture
static bool MayBeSeen(const FSceneView& View, const FVector& Middle, float Radius)
{
    if (!View.IsPerspective())
    {
        return true;
    }

    // The picture is taken to be at most this many times as wide as it is high
    static constexpr float Widest = 2.6f;
    const FVector Away = Middle - View.Eye;
    const float Along = FVector::DotProduct(Away, View.GetForward());
    if (Along < -Radius)
    {
        return false;
    }
    const float Slope = View.GetTanHalfFieldOfView() * Widest;
    const float Aside = LMathLibrary::Sqrt(LMathLibrary::Max(FVector::DotProduct(Away, Away) - Along * Along, 0.0f));
    return Aside <= LMathLibrary::Max(Along, 0.0f) * Slope + Radius * LMathLibrary::Sqrt(1.0f + Slope * Slope);
}

SEffectsSubsystem::SEffectsSubsystem() = default;

SEffectsSubsystem::~SEffectsSubsystem() = default;

void SEffectsSubsystem::RegisterSubsystem(MComponentRegistry& Types)
{
    FSubsystemType Type;
    Type.Group = ETickGroup::Late;
    Type.bLast = true;
    Type.bInEditor = true;
    Types.RegisterSubsystem<SEffectsSubsystem>(MoveTemp(Type));
}

void SEffectsSubsystem::Initialize(MSession& Session)
{
    Files = Session.FindSubsystem<SDataLibrarySubsystem>();
    Jobs = Session.FindSubsystem<MJobSystem>();
}

FEffectPlay SEffectsSubsystem::Play(FAssetId Effect, const FTransform& Place)
{
    FEffectRun& Run = *Runs.Emplace(MakeUnique<FEffectRun>());
    Run.Number = ++LastNumber;
    Run.Asset = Effect;
    Run.Transform = Place;
    return FEffectPlay(Run.Number);
}

FEffectPlay SEffectsSubsystem::Play(const TSharedPtr<const FEffect>& Effect, const FTransform& Place)
{
    const FEffectPlay Play = this->Play(FAssetId(), Place);
    Runs.Last()->Own = Effect;
    return Play;
}

void SEffectsSubsystem::Move(FEffectPlay Effect, const FTransform& Place)
{
    if (FEffectRun* const Run = FindRun(Effect))
    {
        Run->Transform = Place;
    }
}

void SEffectsSubsystem::SetValue(FEffectPlay Effect, FStringView Name, float Number)
{
    FEffectRun* const Run = FindRun(Effect);
    if (Run == nullptr)
    {
        return;
    }
    FEffectValue* Value = Run->Values.FindByPredicate([Name](const FEffectValue& Each) { return Each.Name == Name; });
    if (Value == nullptr)
    {
        Value = &Run->Values.Emplace();
        Value->Name = FString(Name);
    }
    Value->Number = Number;
}

void SEffectsSubsystem::Stop(FEffectPlay Effect)
{
    if (FEffectRun* const Run = FindRun(Effect))
    {
        Run->bStopped = true;
    }
}

void SEffectsSubsystem::Remove(FEffectPlay Effect)
{
    Runs.RemoveAll([Effect](const TUniquePtr<FEffectRun>& Run) { return Run->Number != 0 && Run->Number == Effect.Number; });
}

void SEffectsSubsystem::Change(FEffectPlay Effect, const TSharedPtr<const FEffect>& Changed)
{
    if (FEffectRun* const Run = FindRun(Effect))
    {
        Run->Own = Changed;
    }
}

TArray<int32> SEffectsSubsystem::GetEmitterCounts(FEffectPlay Effect) const
{
    TArray<int32> Counts;
    if (const FEffectRun* const Run = FindRun(Effect))
    {
        for (const FEmitterRun& Emitter : Run->Emitters)
        {
            Counts.Add(Emitter.Count);
        }
    }
    return Counts;
}

bool SEffectsSubsystem::AddBounds(FEffectPlay Effect, FVector& OutMin, FVector& OutMax) const
{
    // How far on each side of the middle most of it is, in times the usual distance
    static constexpr float Most = 1.0f;
    const FEffectRun* const Run = FindRun(Effect);
    float Whole = 0.0f;
    FVector Sum;
    FVector Squares;
    for (int32 Index = 0; Run != nullptr && Index < Run->Emitters.Num(); ++Index)
    {
        const TSharedPtr<TArray<FRenderParticle>>& Shown = Run->Emitters[Index].Shown;
        for (int32 Particle = 0; Shown.IsValid() && Particle < Shown->Num(); ++Particle)
        {
            const FRenderParticle& Each = (*Shown)[Particle];
            const float Weight = Each.Size * Each.Size * static_cast<float>(Each.Color >> 24);
            Whole += Weight;
            Sum += Each.Position * Weight;
            Squares += Each.Position * Each.Position * Weight + FVector::One() * (Each.Size * Each.Size * 0.08f * Weight);
        }
    }
    if (Whole <= 0.0f)
    {
        return false;
    }
    const FVector Middle = Sum / Whole;
    const FVector Spread = Squares / Whole - Middle * Middle;
    const FVector Reach = FVector(LMathLibrary::Sqrt(LMathLibrary::Max(Spread.X, 0.0f)), LMathLibrary::Sqrt(LMathLibrary::Max(Spread.Y, 0.0f)), LMathLibrary::Sqrt(LMathLibrary::Max(Spread.Z, 0.0f))) * Most;
    OutMin = FVector::Min(OutMin, Middle - Reach);
    OutMax = FVector::Max(OutMax, Middle + Reach);
    return true;
}

void SEffectsSubsystem::Restart(FEntity Entity)
{
    Runs.RemoveAll([Entity](const TUniquePtr<FEffectRun>& Run) { return Run->Number == 0 && Run->Entity == Entity; });
}

bool SEffectsSubsystem::IsPlaying(FEffectPlay Effect) const
{
    return FindRun(Effect) != nullptr;
}

int32 SEffectsSubsystem::GetParticleCount() const
{
    int32 Count = 0;
    for (const TUniquePtr<FEffectRun>& Run : Runs)
    {
        for (const FEmitterRun& Emitter : Run->Emitters)
        {
            Count += Emitter.Count;
        }
    }
    return Count;
}

FEffectRun* SEffectsSubsystem::FindRun(FEffectPlay Effect) const
{
    const TUniquePtr<FEffectRun>* const Found = Runs.FindByPredicate([Effect](const TUniquePtr<FEffectRun>& Run) { return Run->Number == Effect.Number; });
    return Effect.Number != 0 && Found != nullptr ? Found->Get() : nullptr;
}

const FEffect* SEffectsSubsystem::FindEffect(const FEffectRun& Run) const
{
    if (Run.Own.IsValid())
    {
        return Run.Own.Get();
    }
    return Files != nullptr && Run.Asset.IsValid() ? Files->Find<FEffect>(Run.Asset) : nullptr;
}

void SEffectsSubsystem::OnEditUpdate(MWorld& World, float DeltaTime)
{
    OnUpdate(World, DeltaTime);
}

void SEffectsSubsystem::FindEffects(MWorld& World)
{
    // Those whose entity or component is gone, or plays another effect, go at once
    TSet<uint32> Known;
    for (int32 Index = Runs.Num() - 1; Index >= 0; --Index)
    {
        FEffectRun& Run = *Runs[Index];
        if (Run.Number != 0)
        {
            continue;
        }
        const CEffectComponent* const Settings = Run.Entity.IsValid() ? Run.Entity.FindComponent<CEffectComponent>() : nullptr;
        const bool bStartsAgain = Settings != nullptr && Run.bStopped && Settings->bPlays;
        if (Settings == nullptr || Settings->Effect != Run.Asset || !Run.Entity.IsActive() || bStartsAgain)
        {
            Runs.RemoveAt(Index);
            continue;
        }
        Known.Add(Run.Entity.GetNumber());
    }
    World.Each<CEffectComponent, CTransformComponent>([this, &Known](FEntity Entity, const CEffectComponent& Settings, const CTransformComponent&)
    {
        if (Settings.bPlays && Settings.Effect.IsValid() && Entity.IsActive() && !Known.Contains(Entity.GetNumber()))
        {
            FEffectRun& Run = *Runs.Emplace(MakeUnique<FEffectRun>());
            Run.Entity = Entity;
            Run.Asset = Settings.Effect;
        }
    });
    const float Blend = World.GetDrawnBlend();
    for (const TUniquePtr<FEffectRun>& Run : Runs)
    {
        if (Run->Number != 0)
        {
            continue;
        }
        const CEffectComponent& Settings = Run->Entity.GetComponent<CEffectComponent>();
        const CTransformComponent& Transform = Run->Entity.GetComponent<CTransformComponent>();
        Run->Transform = Transform.bMoved ? FTransform::Blend(Transform.PreviousWorld, Transform.World, Blend) : Transform.World;
        Run->bStarted = Run->bStarted && Run->Teleports == Transform.Teleports;
        Run->Teleports = Transform.Teleports;
        Run->bStopped = !Settings.bPlays;
        Run->Values = Settings.Values;
        Run->Tint = Settings.Tint;
        Run->DrawOrder = Settings.DrawOrder;
    }
}

void SEffectsSubsystem::OnUpdate(MWorld& World, float DeltaTime)
{
    if (Runs.IsEmpty() && !World.HasAny<CEffectComponent>())
    {
        return;
    }
    ENGINE_TRACE_SCOPE("Effects.Update");
    FindEffects(World);

    // In a 2D scene effects lie on its plane, as the renderer draws them there
    const bool bFlat = LRenderFramesLibrary::IsFlat(World);
    const FScenePlane Plane = FScenePlane::Of(World);
    const FVector Fall = (bFlat ? Plane.FromPlane(FVector2(0.0f, -1.0f)) : FVector(0.0f, 0.0f, -1.0f)) * Gravity;
    const float Passed = LMathLibrary::Clamp(DeltaTime, 0.0f, LongestPause);
    const TOptional<float> Floor = Scene.Floor;
    Scene = FParticleScene::Of(World);
    Scene.Floor = Floor;

    // What has to be done for each effect, which is little
    struct FWork final
    {
        const FEffect* Effect = nullptr;
        FEffectRun* Run = nullptr;
        float Seconds = 0.0f;
        int32 FirstMoment = 0;
    };
    TArray<FWork> Works;
    int32 MomentCount = 0;
    for (const TUniquePtr<FEffectRun>& Each : Runs)
    {
        FEffectRun& Run = *Each;
        const FEffect* const Effect = FindEffect(Run);
        if (Effect == nullptr)
        {
            Run.Emitters.Clear();
            continue;
        }

        // One that never ends rests while nobody sees it, and catches up once somebody does
        const bool bEndless = !Run.bStopped && !Effect->Emitters.ContainsByPredicate([](const FParticleEmitter& Emitter) { return !Emitter.bLoops && !Emitter.WaitsForOthers(); });
        if (Run.bStarted && !Run.bSeen && bEndless && !bKeepsMoving)
        {
            Run.Rested += Passed;
            continue;
        }
        Run.Before = Run.Place;
        Run.Place = bFlat ? FParticlePlace::MakeFlat(Run.Transform, Plane) : FParticlePlace::Make(Run.Transform);
        FWork Work;
        Work.Effect = Effect;
        Work.Run = &Run;
        Work.Seconds = Passed + LMathLibrary::Min(Run.Rested, LongestRest);
        if (!Run.bStarted)
        {
            Run.Before = Run.Place;
            for (FEmitterRun& Emitter : Run.Emitters)
            {
                ++Emitter.Strand;
            }
            Work.Seconds += Run.Emitters.IsEmpty() ? Effect->WarmUp : 0.0f;
        }
        Run.bStarted = true;
        Run.Rested = 0.0f;
        Run.bSeen = Run.bSeen && Passed <= 0.0f;
        Run.Fall = Fall;
        Run.Scene = &Scene;
        Run.Wind = LWindsLibrary::GetVelocity(World, Run.Place.Location);
        Run.Taken = Run.Values;
        for (const FEffectValue& Value : Effect->Values)
        {
            if (!Run.Taken.ContainsByPredicate([&Value](const FEffectValue& Taken) { return Taken.Name == Value.Name; }))
            {
                Run.Taken.Add(Value);
            }
        }
        for (int32 Index = Run.Emitters.Num(); Index < Effect->Emitters.Num(); ++Index)
        {
            FEmitterRun& Emitter = Run.Emitters.Emplace();
            Emitter.Number = ++LastEmitter;
            Emitter.Random = FRandomStream(HashCombine(static_cast<uint64>(Run.Number) + Run.Entity.GetNumber(), static_cast<uint64>(Index) + 1));
        }
        Run.Emitters.SetNum(Effect->Emitters.Num());
        Work.FirstMoment = MomentCount;
        MomentCount += Run.Emitters.Num();
        Works.Add(Work);
    }

    // First each effect on its own: long steps cut into several, and what appears in the last one
    TArray<FParticleMoment> Moments;
    Moments.SetNum(MomentCount);
    RunEach(Works.Num(), [&Works, &Moments](int32 Index)
    {
        ENGINE_TRACE_SCOPE("Effects.Begin");
        FWork& Work = Works[Index];
        FEffectRun& Run = *Work.Run;
        for (; Work.Seconds > LongestStep; Work.Seconds -= LongestStep)
        {
            LParticleStepsLibrary::Step(*Work.Effect, Run, LongestStep);
            Run.Before = Run.Place;
        }
        LParticleStepsLibrary::Listen(*Work.Effect, Run, Work.Seconds);
        for (int32 Emitter = 0; Emitter < Run.Emitters.Num(); ++Emitter)
        {
            FParticleMoment& Moment = Moments[Work.FirstMoment + Emitter];
            Moment = LParticleStepsLibrary::MakeMoment(Run, Work.Effect->Emitters[Emitter], Run.Emitters[Emitter], Work.Seconds);
            LParticleStepsLibrary::Begin(*Work.Effect, Run, Emitter, Moment);
            LParticleStepsLibrary::PrepareShown(Work.Effect->Emitters[Emitter], Run.Emitters[Emitter]);
        }
    });

    // Then the particles in parts of the same size, however many each emitter has
    TArray<FParticlePart> Parts;
    for (const FWork& Work : Works)
    {
        for (int32 Emitter = 0; Emitter < Work.Run->Emitters.Num(); ++Emitter)
        {
            FEmitterRun& Run = Work.Run->Emitters[Emitter];
            for (int32 First = 0; First < Run.Count; First += LParticleStepsLibrary::MostAtOnce)
            {
                FParticlePart& Part = Parts.Emplace();
                Part.Emitter = &Work.Effect->Emitters[Emitter];
                Part.Run = &Run;
                Part.Moment = &Moments[Work.FirstMoment + Emitter];
                Part.Tint = Work.Run->Tint;
                Part.First = First;
                Part.Count = LMathLibrary::Min(Run.Count - First, LParticleStepsLibrary::MostAtOnce);
            }
        }
    }
    RunEach(Parts.Num(), [&Parts](int32 Index)
    {
        ENGINE_TRACE_SCOPE("Effects.Part");
        FParticlePart& Part = Parts[Index];
        if (const int32 Older = LMathLibrary::Min(Part.Run->Older - Part.First, Part.Count); Older > 0)
        {
            LParticleStepsLibrary::Move(*Part.Emitter, *Part.Run, *Part.Moment, Part.First, Older, Part.Hits);
        }
        LParticleStepsLibrary::Show(*Part.Emitter, *Part.Run, *Part.Moment, Part.Tint, Part.First, Part.Count, Part.Min, Part.Max);
    });
    for (const FParticlePart& Part : Parts)
    {
        FRenderParticles& Drawn = Part.Run->Drawn;
        Drawn.BoundsMin = Part.First == 0 ? Part.Min : FVector::Min(Drawn.BoundsMin, Part.Min);
        Drawn.BoundsMax = Part.First == 0 ? Part.Max : FVector::Max(Drawn.BoundsMax, Part.Max);
        Part.Run->Happened.Append(Part.Hits);
    }
    RunEach(Works.Num(), [&Works](int32 Index)
    {
        FEffectRun& Run = *Works[Index].Run;
        for (int32 Emitter = 0; Emitter < Run.Emitters.Num(); ++Emitter)
        {
            const FParticleEmitter& Settings = Works[Index].Effect->Emitters[Emitter];
            if (const TOptional<FParticleBand> Band = Settings.Look.IsSet() ? Settings.Look.Get()->GetBand() : TOptional<FParticleBand>(); Band.IsSet())
            {
                const int32 From = LParticleStepsLibrary::FindFollowed(*Works[Index].Effect, Settings);
                LParticleBandsLibrary::Link(Run.Emitters[Emitter], Band.GetValue(), From != IndexNone ? &Run.Emitters[From] : nullptr, Run.Place.Location);
            }
        }
    });
    for (const FWork& Work : Works)
    {
        for (FEmitterRun& Emitter : Work.Run->Emitters)
        {
            Emitter.Drawn.DrawOrder = Work.Run->DrawOrder;
            Emitter.Drawn.Place = Work.Run->Place.Location;
        }
    }
    ENGINE_TRACE_COUNTER("Effects.Particles", GetParticleCount());

    // Effects of the game that are over
    Runs.RemoveAll([](const TUniquePtr<FEffectRun>& Run)
    {
        return Run->Number != 0 && Run->bStarted && !Run->Emitters.ContainsByPredicate([](const FEmitterRun& Emitter) { return !Emitter.bOver; });
    });
}

void SEffectsSubsystem::OnOriginShifted(MWorld&, const FVector& Offset)
{
    for (const TUniquePtr<FEffectRun>& Run : Runs)
    {
        Run->Transform.Location = Run->Transform.Location - Offset;
        Run->Place.Location = Run->Place.Location - Offset;
        Run->Before.Location = Run->Before.Location - Offset;
        for (FEmitterRun& Emitter : Run->Emitters)
        {
            // The places come after the ages and the lives
            for (int32 Index = 0; Index < Emitter.Count; ++Index)
            {
                Emitter.Numbers[2 * Emitter.Room + Index] -= Offset.X;
                Emitter.Numbers[3 * Emitter.Room + Index] -= Offset.Y;
                Emitter.Numbers[4 * Emitter.Room + Index] -= Offset.Z;
                Emitter.Ways[Index].Place = Emitter.Ways[Index].Place - Offset;
            }
            if (Emitter.Shown.IsValid())
            {
                for (FRenderParticle& Particle : *Emitter.Shown)
                {
                    Particle.Position = Particle.Position - Offset;
                }
            }
            Emitter.Drawn.Place = Emitter.Drawn.Place - Offset;
            Emitter.Drawn.BoundsMin = Emitter.Drawn.BoundsMin - Offset;
            Emitter.Drawn.BoundsMax = Emitter.Drawn.BoundsMax - Offset;
        }
    }
}

void SEffectsSubsystem::AddToView(MWorld&, FSceneView& View)
{
    for (const TUniquePtr<FEffectRun>& Run : Runs)
    {
        Run->bSeen = Run->bSeen || MayBeSeen(View, Run->Place.Location, RoomAround * LMathLibrary::Max(Run->Place.GetScale(), 1.0f));
        for (const FEmitterRun& Emitter : Run->Emitters)
        {
            if (Emitter.Count > 0 && Emitter.Shown.IsValid()
                && MayBeSeen(View, (Emitter.Drawn.BoundsMin + Emitter.Drawn.BoundsMax) * 0.5f, (Emitter.Drawn.BoundsMax - Emitter.Drawn.BoundsMin).Length() * 0.5f))
            {
                Run->bSeen = true;
                View.Particles.Add(Emitter.Drawn);
            }
            else if (Emitter.Count > 0 && Emitter.Drawn.Meshes.IsValid())
            {
                // Its shadow may still be seen, and the views of the editor share the meshes that are kept
                View.Particles.Add(Emitter.Drawn);
            }
        }
    }
}

void SEffectsSubsystem::RunEach(int32 Count, const TFunction<void(int32)>& Work) const
{
    const auto Run = [&Work](int32 Begin, int32 End, int32)
    {
        for (int32 Index = Begin; Index < End; ++Index)
        {
            Work(Index);
        }
    };
    if (Jobs != nullptr)
    {
        Jobs->ParallelFor(Count, 1, Run);
    }
    else
    {
        Run(0, Count, 0);
    }
}
