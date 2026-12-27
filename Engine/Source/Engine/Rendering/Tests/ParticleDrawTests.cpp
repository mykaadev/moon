#include "Rendering/Libraries/LParticleDrawsLibrary.h"

#include <doctest/doctest.h>

// Particles of an emitter at the distances Away in front of the eye, which looks along X
static FRenderParticles MakeParticles(TArrayView<const float> Away)
{
    const TSharedPtr<TArray<FRenderParticle>> Each = MakeShared<TArray<FRenderParticle>>();
    FRenderParticles Particles;
    Particles.BoundsMin = FVector(Away[0], 0.0f, 0.0f);
    Particles.BoundsMax = Particles.BoundsMin;
    for (const float Distance : Away)
    {
        Each->Emplace().Position = FVector(Distance, 0.0f, 0.0f);
        Particles.BoundsMin.X = LMathLibrary::Min(Particles.BoundsMin.X, Distance);
        Particles.BoundsMax.X = LMathLibrary::Max(Particles.BoundsMax.X, Distance);
    }
    Particles.Place = Particles.BoundsMin;
    Particles.Each = Each;
    return Particles;
}

TEST_CASE("Particles.DrawOrder")
{
    // The far effect first, each from its farthest particle to its nearest; nothing of the one behind the eye
    FDrawScene Scene;
    static constexpr float Close[] = {120.0f, 300.0f, 110.0f, 200.0f};
    static constexpr float Behind[] = {-500.0f};
    static constexpr float Far[] = {900.0f, 1000.0f};
    Scene.View.Particles.Add(MakeParticles(Close));
    Scene.View.Particles.Add(MakeParticles(Behind));
    Scene.View.Particles.Add(MakeParticles(Far));
    Scene.ParticleTextures.SetNum(3);
    Scene.ViewProjection = Scene.View.GetViewProjection(FVector2(1600.0f, 900.0f));
    const TArray<int32> Seen = LParticleDrawsLibrary::FindSeen(Scene);
    REQUIRE(Seen.Num() == 2);
    CHECK(Seen[0] == 2);
    CHECK(Seen[1] == 0);
    REQUIRE(LParticleDrawsLibrary::Count(Scene, Seen) == 6);
    TArray<FRenderParticle> Out;
    Out.SetNum(6);
    TArray<FDrawParticleGroup> Groups;
    Groups.SetNum(2);
    LParticleDrawsLibrary::Write(Scene, Seen, Out.GetData(), Groups.GetData());
    const float Expected[] = {1000.0f, 900.0f, 300.0f, 200.0f, 120.0f, 110.0f};
    for (int32 Index = 0; Index < 6; ++Index)
    {
        CHECK(Out[Index].Position.X == Expected[Index]);
        CHECK(Out[Index].Group == (Index < 2 ? 0 : 1));
    }
}

TEST_CASE("Particles.Facing")
{
    // Whichever way one faces, its top points where it was asked to
    const FVector Ways[] = {FVector(0.0f, 0.0f, 1.0f), FVector(0.0f, 0.0f, -1.0f), FVector(1.0f, 0.0f, 0.0f), FVector(0.3f, -0.7f, 0.2f).GetSafeNormal()};
    for (const FVector& Way : Ways)
    {
        FRenderParticle Particle;
        Particle.SetAlong(Way);
        const FVector Facing = Particle.GetAlong();
        CHECK(FVector::DotProduct(Facing, Way) > 0.9999f);
        const FVector Top = FVector::CrossProduct(Way, FVector(0.2f, 0.9f, -0.4f)).GetSafeNormal();
        const float Turn = Particle.FindTurn(Top) * 2.0f * LMathLibrary::Pi;
        FVector Right;
        FVector Up;
        Particle.GetSides(Right, Up);
        CHECK(FVector::DotProduct(Up * LMathLibrary::Cos(Turn) - Right * LMathLibrary::Sin(Turn), Top) > 0.9999f);

        // A mesh stands on the same way, with its front where the top of a picture is
        Particle.Turn = static_cast<uint16>(static_cast<int32>(Particle.FindTurn(Top) * 65536.0f) & 0xFFFF);
        CHECK(FVector::DotProduct(Particle.GetRotation().RotateVector(FVector::Up()), Way) > 0.9999f);
        CHECK(FVector::DotProduct(Particle.GetRotation().RotateVector(FVector::Forward()), Top) > 0.9999f);
    }
}
