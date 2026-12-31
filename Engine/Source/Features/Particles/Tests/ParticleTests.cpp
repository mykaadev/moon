#include "Core/Jobs/Objects/MJobSystem.h"
#include "Particles/Libraries/LParticleBandsLibrary.h"
#include "Particles/Libraries/LParticleStepsLibrary.h"
#include "Particles/Subsystems/SEffectsSubsystem.h"
#include "Particles/Types/ParticleLooks.h"
#include "Particles/Types/ParticleModules.h"
#include "Physics2D/Components/CCollider2DComponent.h"
#include "Physics2D/Subsystems/SPhysics2DSubsystem.h"
#include "Rendering/Types/RenderingTypes.h"
#include "World/Components/CSceneSettingsComponent.h"
#include "World/Components/CTransformComponent.h"
#include "World/Objects/MWorld.h"

#include <doctest/doctest.h>

// An effect with one emitter that has Modules
static FEffect MakeEffect(bool bLoops, const TArray<TAnyOf<FParticleModule>>& Modules)
{
    FEffect Effect;
    FParticleEmitter& Emitter = Effect.Emitters.Emplace();
    Emitter.bLoops = bLoops;
    Emitter.Modules = Modules;
    Emitter.Look = FParticleSpriteLook();
    return Effect;
}

// A module that lets particles live for Seconds
static FParticleLifeModule MakeLife(float Seconds)
{
    FParticleLifeModule Life;
    Life.Seconds = Seconds;
    return Life;
}

// Effect after it played for Seconds, in steps of StepTime
static FEffectRun Play(const FEffect& Effect, float Seconds, float StepTime)
{
    FEffectRun Run;
    Run.Fall = FVector(0.0f, 0.0f, -980.0f);
    const int32 Steps = LMathLibrary::RoundToInt(Seconds / StepTime);
    for (int32 Step = 0; Step < Steps; ++Step)
    {
        LParticleStepsLibrary::Step(Effect, Run, StepTime);
    }
    return Run;
}

TEST_CASE("Particles.Burst")
{
    // Ten stones fall for a second, and are gone after their life
    FParticleBurstModule Burst;
    Burst.Count = 10.0f;
    const FEffect Effect = MakeEffect(false, {Burst, MakeLife(1.5f), FParticleGravityModule()});
    const FEffectRun Falling = Play(Effect, 1.0f, 1.0f / 120.0f);
    const FEmitterRun& Emitter = Falling.Emitters[0];
    REQUIRE(Emitter.Count == 10);
    const float Height = Emitter.Numbers[4 * Emitter.Room];
    CHECK(Height == doctest::Approx(-490.0f).epsilon(0.02));

    // One that loops does it again in each round, also late in it
    Burst.At = 0.9f;
    FEffect Loop = MakeEffect(true, {Burst, MakeLife(10.0f)});
    Loop.Emitters[0].Duration = 1.0f;
    CHECK(Play(Loop, 0.8f, 1.0f / 60.0f).Emitters[0].Count == 0);
    CHECK(Play(Loop, 1.5f, 1.0f / 60.0f).Emitters[0].Count == 10);
    CHECK(Play(Loop, 3.5f, 1.0f / 60.0f).Emitters[0].Count == 30);
    const FEffectRun Over = Play(Effect, 2.5f, 1.0f / 120.0f);
    CHECK(Over.Emitters[0].Count == 0);
    CHECK(Over.Emitters[0].bOver);
}

TEST_CASE("Particles.Ground")
{
    // A stone falls half a meter, bounces, and then lies on the ground
    FParticleBurstModule Burst;
    Burst.Count = 1.0f;
    FParticleGroundModule Ground;
    Ground.Height = -50.0f;
    const FEffect Effect = MakeEffect(false, {Burst, MakeLife(20.0f), FParticleGravityModule(), Ground});
    float Lowest = 0.0f;
    float Highest = -50.0f;
    for (float Seconds = 0.1f; Seconds < 1.0f; Seconds += 0.05f)
    {
        const FEffectRun Run = Play(Effect, Seconds, 1.0f / 60.0f);
        const float Height = Run.Emitters[0].Numbers[4 * Run.Emitters[0].Room];
        Lowest = LMathLibrary::Min(Lowest, Height);
        Highest = Seconds > 0.4f ? LMathLibrary::Max(Highest, Height) : Highest;
    }
    CHECK(Lowest > -52.0f);
    CHECK(Highest > -45.0f);
    const FEffectRun Rest = Play(Effect, 8.0f, 1.0f / 60.0f);
    CHECK(Rest.Emitters[0].Numbers[4 * Rest.Emitters[0].Room] == doctest::Approx(-50.0f).epsilon(0.03));
}

TEST_CASE("Particles.Collide")
{
    // A fast one meets a thin wall of a 2D scene, bounces back and comes to rest on the ground
    const TUniquePtr<MWorld> World = MWorld::Create();
    CSceneSettingsComponent& Settings = World->CreateEntity("World Settings").AddComponent<CSceneSettingsComponent>();
    Settings.bFlat = true;
    Settings.Plane = EScenePlane::Side;
    SPhysics2DSubsystem& Physics = World->AddSubsystem<SPhysics2DSubsystem>(ETickGroup::Physics);
    for (const bool bWall : {false, true})
    {
        const FEntity Entity = World->CreateEntity(bWall ? "Wall" : "Ground");
        Entity.AddComponent<CTransformComponent>().Local.Location = bWall ? FVector(0.0f, 200.0f, 0.0f) : FVector(0.0f, 0.0f, -60.0f);
        CCollider2DComponent& Collider = Entity.AddComponent<CCollider2DComponent>();
        Collider.Shape = ECollider2DShape::Box;
        Collider.Size = bWall ? FVector2(4.0f, 1000.0f) : FVector2(10000.0f, 20.0f);
    }
    World->FixedUpdate(1.0f / 60.0f);
    CHECK(Physics.CastRay(FVector2(0.0f, 0.0f), FVector2(300.0f, 0.0f)).Get({}).Distance == doctest::Approx(198.0f));
    CHECK_FALSE(World->GetSolids().MayHaveSolid(FVector(0.0f, -50.0f, -20.0f), FVector(0.0f, 50.0f, 20.0f)));

    FParticleBurstModule Burst;
    Burst.Count = 1.0f;
    FParticleSpeedModule Speed;
    Speed.Speed = 3000.0f;
    Speed.Direction = FVector(0.0f, 1.0f, 0.0f);
    Speed.Spread = 0.0f;
    const FEffect Effect = MakeEffect(false, {FParticleCollideModule(), Burst, MakeLife(20.0f), Speed, FParticleGravityModule()});
    const FParticleScene Scene = FParticleScene::Of(*World);
    FEffectRun Run;
    Run.Fall = FVector(0.0f, 0.0f, -980.0f);
    Run.Scene = &Scene;
    float Farthest = 0.0f;
    for (int32 Step = 0; Step < 600; ++Step)
    {
        LParticleStepsLibrary::Step(Effect, Run, 1.0f / 60.0f);
        Farthest = LMathLibrary::Max(Farthest, Run.Emitters[0].Numbers[3 * Run.Emitters[0].Room]);
    }
    const FEmitterRun& Emitter = Run.Emitters[0];
    CHECK(Farthest < 198.0f);
    CHECK(Farthest > 150.0f);
    CHECK(Emitter.Numbers[4 * Emitter.Room] == doctest::Approx(-47.5f).epsilon(0.01));
    CHECK(Emitter.Numbers[6 * Emitter.Room] == 0.0f);
    CHECK(Emitter.Ups[0] == FVector::Up());
}

TEST_CASE("Particles.AfterAnother")
{
    // Ten drops fall on a floor, and each splashes into three
    FParticleBurstModule Burst;
    Burst.Count = 10.0f;
    FParticleCollideModule Collide;
    Collide.bGoes = true;
    Collide.Radius = 0.0f;
    FEffect Rain = MakeEffect(false, {Burst, MakeLife(5.0f), FParticleGravityModule(), Collide});
    Rain.Emitters[0].Name = "Drops";
    FParticleAfterModule After;
    After.Emitter = "Drops";
    After.When = EParticleEvent::Hits;
    After.Count = 3.0f;
    Rain.Emitters.Add(MakeEffect(true, {After, MakeLife(1.0f)}).Emitters[0]);
    FParticleScene Scene;
    Scene.Floor = -100.0f;
    FEffectRun Run;
    Run.Fall = FVector(0.0f, 0.0f, -980.0f);
    Run.Scene = &Scene;
    int32 Most = 0;
    for (int32 Step = 0; Step < 150; ++Step)
    {
        LParticleStepsLibrary::Step(Rain, Run, 1.0f / 60.0f);
        Most = LMathLibrary::Max(Most, Run.Emitters[1].Count);
        for (int32 Index = 0; Index < Run.Emitters[1].Count; ++Index)
        {
            CHECK(Run.Emitters[1].Numbers[4 * Run.Emitters[1].Room + Index] == doctest::Approx(-100.0f).epsilon(0.01));
        }
    }
    CHECK(Most == 30);
    CHECK(Run.Emitters[0].bOver);
    CHECK(Run.Emitters[1].bOver);

    // A trail has no gaps, however far its particle goes in one step
    Burst.Count = 1.0f;
    FParticleSpeedModule Speed;
    Speed.Speed = 1000.0f;
    Speed.Spread = 0.0f;
    FEffect Trail = MakeEffect(false, {Burst, MakeLife(5.0f), Speed});
    Trail.Emitters[0].Name = "Rocket";
    After.Emitter = "Rocket";
    After.When = EParticleEvent::Lives;
    After.Count = 100.0f;
    Trail.Emitters.Add(MakeEffect(true, {After, MakeLife(5.0f)}).Emitters[0]);
    for (const float StepTime : {1.0f / 20.0f, 1.0f / 144.0f})
    {
        const FEffectRun Flying = Play(Trail, 1.0f, StepTime);
        const FEmitterRun& Behind = Flying.Emitters[1];
        CHECK(Behind.Count >= 93);
        CHECK(Behind.Count <= 101);
        TArray<float> Heights;
        for (int32 Index = 0; Index < Behind.Count; ++Index)
        {
            Heights.Add(Behind.Numbers[4 * Behind.Room + Index]);
            CHECK(Behind.Owners[Index] == Flying.Emitters[0].Ids[0]);
        }
        Heights.Sort();
        for (int32 Index = 1; Index < Heights.Num(); ++Index)
        {
            CHECK(Heights[Index] - Heights[Index - 1] == doctest::Approx(10.0f).epsilon(0.01));
        }
        CHECK(Flying.Emitters[0].Numbers[4 * Flying.Emitters[0].Room] - Heights.Last() < 10.1f);
    }
}

TEST_CASE("Particles.Ribbon")
{
    // Two rockets, each with a trail: a band goes along the particles of each, from the oldest to the newest, and ends at its rocket
    FParticleBurstModule Burst;
    Burst.Count = 2.0f;
    FParticleSpeedModule Speed;
    Speed.Speed = 1000.0f;
    Speed.Spread = 60.0f;
    FEffect Trail = MakeEffect(false, {Burst, MakeLife(5.0f), Speed});
    Trail.Emitters[0].Name = "Rocket";
    FParticleAfterModule After;
    After.Emitter = "Rocket";
    After.When = EParticleEvent::Lives;
    After.Count = 50.0f;
    Trail.Emitters.Add(MakeEffect(true, {After, MakeLife(0.5f)}).Emitters[0]);
    FParticleRibbonLook Look;
    Look.TextureLength = 100.0f;
    Trail.Emitters[1].Look = Look;
    FEffectRun Run = Play(Trail, 2.0f, 1.0f / 60.0f);
    FEmitterRun& Behind = Run.Emitters[1];
    FParticleMoment Moment;
    FVector Min;
    FVector Max;
    LParticleStepsLibrary::PrepareShown(Trail.Emitters[1], Behind);
    LParticleStepsLibrary::Show(Trail.Emitters[1], Behind, Moment, FColor::White(), 0, Behind.Count, Min, Max);
    LParticleBandsLibrary::Link(Behind, Look.GetBand().GetValue(), &Run.Emitters[0], FVector());
    const TArray<FRenderParticle>& Shown = *Behind.Shown;
    REQUIRE(Shown.Num() == Behind.Count + 2);
    int32 Ends = 0;
    for (int32 Index = 0; Index < Shown.Num(); ++Index)
    {
        if (Shown[Index].Stretch == 0)
        {
            // One without a size went in this step, and is no part of a band
            Ends += Shown[Index].Size > 0.0f ? 1 : 0;
            continue;
        }
        const FRenderParticle& Next = Shown[Index + Shown[Index].Stretch];
        const FVector Way = Next.Position - Shown[Index].Position;
        CHECK(Way.Length() < 20.5f);
        CHECK(FVector::DotProduct(Way.GetSafeNormal(), Shown[Index].GetAlong()) > 0.999f);
        CHECK(Next.GetPlaceAlong() - Shown[Index].GetPlaceAlong() == doctest::Approx(Way.Length() / 100.0f).epsilon(0.01));
    }
    CHECK(Ends == 2);
}

TEST_CASE("Particles.Rate")
{
    // As many particles, spread as far, however many frames a second has
    FParticleRateModule Rate;
    Rate.PerSecond = 100.0f;
    FParticleSpeedModule Speed;
    Speed.Speed = 100.0f;
    Speed.Spread = 0.0f;
    const FEffect Effect = MakeEffect(true, {Rate, MakeLife(1.0f), Speed});
    for (const float StepTime : {1.0f / 20.0f, 1.0f / 144.0f})
    {
        const FEffectRun Run = Play(Effect, 3.0f, StepTime);
        const FEmitterRun& Emitter = Run.Emitters[0];
        CHECK(Emitter.Count >= 99);
        CHECK(Emitter.Count <= 106);

        // One each centimeter: no gap between those of one step and those of the next
        TArray<float> Heights;
        for (int32 Index = 0; Index < Emitter.Count; ++Index)
        {
            Heights.Add(Emitter.Numbers[4 * Emitter.Room + Index]);
        }
        Heights.Sort();
        for (int32 Index = 1; Index < Heights.Num(); ++Index)
        {
            CHECK(Heights[Index] - Heights[Index - 1] < 2.1f);
        }
    }
}

TEST_CASE("Particles.StandsStill")
{
    // Steps without time, such as those while a scene loads, change nothing of what comes after them
    FParticleRateModule Rate;
    Rate.PerSecond = FParticleNumber(50.0f, 150.0f);
    const FEffect Effect = MakeEffect(true, {Rate, MakeLife(1.0f), FParticleBallModule()});
    const FEffectRun Straight = Play(Effect, 1.0f, 1.0f / 60.0f);
    FEffectRun Held;
    Held.Fall = Straight.Fall;
    for (int32 Step = 0; Step < 60; ++Step)
    {
        LParticleStepsLibrary::Step(Effect, Held, 0.0f);
        LParticleStepsLibrary::Step(Effect, Held, 1.0f / 60.0f);
    }
    CHECK(Held.Emitters[0].Count == Straight.Emitters[0].Count);
    CHECK(Held.Emitters[0].Numbers == Straight.Emitters[0].Numbers);
}

TEST_CASE("Particles.Play")
{
    const TUniquePtr<MWorld> World = MWorld::Create();
    SEffectsSubsystem Effects;
    FParticleRateModule Rate;
    Rate.PerSecond = 100.0f;
    const TSharedPtr<const FEffect> Endless = MakeShared<FEffect>(MakeEffect(true, {Rate, MakeLife(1.0f)}));
    const auto Wait = [&World, &Effects](float Seconds, const FQuat& Looks)
    {
        FSceneView View;
        View.Eye = FVector(-500.0f, 0.0f, 0.0f);
        View.Rotation = Looks;
        for (float Passed = 0.0f; Passed < Seconds; Passed += 1.0f / 60.0f)
        {
            World->GetViews().EndFrame();
            Effects.OnUpdate(*World, 1.0f / 60.0f);
            World->GetViews().Add(View.GetWorldView());
            View.Particles.Clear();
            Effects.AddToView(*World, View);
        }
        return View.Particles.Num();
    };
    const FEffectPlay Play = Effects.Play(Endless, FTransform());
    CHECK(Wait(2.0f, FQuat::Identity()) == 1);
    CHECK(Effects.GetParticleCount() >= 99);

    // Behind the eye it rests, and it is as before once somebody looks
    const FQuat Away = FQuat::FromAxisAngle(FVector::Up(), LMathLibrary::Pi);
    CHECK(Wait(5.0f, Away) == 0);
    CHECK(Effects.GetParticleCount() >= 99);
    CHECK(Wait(0.1f, FQuat::Identity()) == 1);

    // While it rests it is moved to where somebody looks, and wakes there
    CHECK(Wait(2.0f, Away) == 0);
    Effects.Move(Play, FTransform(FVector(-1000.0f, 0.0f, 0.0f)));
    CHECK(Wait(0.1f, Away) == 1);
    Effects.Move(Play, FTransform());
    CHECK(Wait(0.1f, FQuat::Identity()) == 1);

    // Its particles live on after Stop, and then it is over
    Effects.Stop(Play);
    CHECK(Wait(0.5f, FQuat::Identity()) == 1);
    CHECK(Effects.IsPlaying(Play));
    Wait(1.0f, FQuat::Identity());
    CHECK_FALSE(Effects.IsPlaying(Play));
}
