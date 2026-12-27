#pragma once

#include "Core/CoreMinimal.h"
#include "Core/Math/Types/FRandomStream.h"
#include "Particles/Types/FEffect.h"
#include "Particles/Types/FParticleEvent.h"
#include "Particles/Types/FParticlePlace.h"
#include "Particles/Types/FParticleScene.h"
#include "Rendering/Types/FRenderParticles.h"
#include "World/Types/FEntity.h"

// The particles of one emitter while it plays
struct FEmitterRun final
{
    /** How many numbers each particle has, in the order of FParticleRange from Age to Random */
    static constexpr int32 NumbersEach = 12;

    /** The numbers: those of one kind for every particle, then those of the next. There is room for Room particles */
    TArray<float> Numbers;
    TArray<uint32> Colors;
    TArray<FVector> Ups;
    TArray<FParticleWay> Ways;
    int32 Room = 0;

    /** The number that each has for its life, counted from 1, and that of the particle of another emitter that it came from, or Strand */
    TArray<uint32> Ids;
    TArray<uint32> Owners;
    uint32 LastId = 0;

    /** What the particles that came from no other have as owner, with the highest bit set. Another one after the effect jumped, so that no
     * band goes from one place to the other */
    uint32 Strand = 1u << 31;

    /** By particle, where a band goes along them: how far along it each is, in centimeters; negative until that is known */
    TArray<float> Lengths;

    /** True while particles of its own may appear */
    bool bAppears = false;

    /** What happened to its particles since the last step, and before that, which those who wait for it see in this one */
    TArray<FParticleEvent> Happened;
    TArray<FParticleEvent> Told;

    /** What others wait for: a bit for each EParticleEvent */
    uint32 Heard = 0;

    /** How many particles there are, and how many of them were there before this step */
    int32 Count = 0;
    int32 Older = 0;

    /** By module: the part of a particle that is left to appear */
    TArray<float> Parts;

    /** How long the effect has played, in seconds */
    float Time = 0.0f;

    /** True once no particle is left and none will come */
    bool bOver = false;

    /** Where its random numbers come from */
    FRandomStream Random = FRandomStream(1);

    /** Its number in the world, which no other has */
    uint32 Number = 0;

    /** What is drawn, written anew in each frame, and the arrays that it takes turns with: the renderer still holds the last ones */
    TSharedPtr<TArray<FRenderParticle>> Shown;
    TArray<TSharedPtr<TArray<FRenderParticle>>> Turns;
    FRenderParticles Drawn;
};

// An effect while it plays
struct FEffectRun final
{
    /** The entity whose component plays it, or none */
    FEntity Entity;

    /** Its number when Play started it, else 0 */
    uint32 Number = 0;

    /** The asset, or the effect itself when it is no asset */
    FAssetId Asset;
    TSharedPtr<const FEffect> Own;

    /** Its emitters, in the order of the effect */
    TArray<FEmitterRun> Emitters;

    /** Where it is, and where it was in the last step */
    FTransform Transform;
    FParticlePlace Place;
    FParticlePlace Before;
    uint32 Teleports = 0;

    /** What its component or the game sets */
    TArray<FEffectValue> Values;
    FColor Tint = FColor::White();
    int32 DrawOrder = 0;

    /** The values of the effect with those in place, for this step */
    TArray<FEffectValue> Taken;

    /** How the air moves where it is */
    FVector Wind;

    /** How things fall there */
    FVector Fall;

    /** What its particles can hit, or null */
    const struct FParticleScene* Scene = nullptr;

    /** True once it took its first step, and while no more particles appear */
    bool bStarted = false;
    bool bStopped = false;

    /** True when a view of the last frame may have shown it, and how long it has rested since one did, in seconds */
    bool bSeen = true;
    float Rested = 0.0f;
};
