#include "Particles/Types/FEffect.h"

#include "Particles/Types/ParticleLooks.h"
#include "Particles/Types/ParticleModules.h"

FEffect FEffect::MakeNew()
{
    FParticleEmitter Emitter;
    Emitter.Name = "Dots";
    Emitter.Modules.Add(FParticleRateModule());
    Emitter.Modules.Add(FParticleLifeModule());
    Emitter.Modules.Add(FParticleSpeedModule());
    Emitter.Modules.Add(FParticleSizeModule());
    Emitter.Modules.Add(FParticleGravityModule());
    Emitter.Modules.Add(FParticleColorOverLifeModule());
    Emitter.Look = FParticleSpriteLook();
    FEffect Effect;
    Effect.Emitters.Add(MoveTemp(Emitter));
    return Effect;
}
