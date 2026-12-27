#include "Particles/Types/FEffect.h"

#include "Particles/Types/ParticleLooks.h"
#include "Particles/Types/ParticleModules.h"

bool FParticleEmitter::WaitsForOthers() const
{
    bool bWaits = false;
    for (const TAnyOf<FParticleModule>& Each : Modules)
    {
        if (const FParticleModule* const Module = Each.Get(); Module != nullptr && Module->bOn && Module->GetGroup() == EParticleGroup::Appear)
        {
            if (Module->GetSource().Emitter.IsEmpty())
            {
                return false;
            }
            bWaits = true;
        }
    }
    return bWaits;
}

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
