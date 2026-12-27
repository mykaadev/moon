#include "Assets/Registries/MAssetTypeRegistry.h"
#include "Core/Modules/Objects/MModule.h"
#include "Core/Modules/Objects/MRegistries.h"
#include "Particles/Subsystems/SEffectsSubsystem.h"
#include "Particles/Types/FEffect.h"
#include "World/DataFiles/Libraries/LDataAssetTypesLibrary.h"
#include "World/Registries/MComponentRegistry.h"

// Effects made of particles, such as fire, smoke and sparks, and the subsystem that plays them
class MParticlesModule final : public MModule
{
public: // Functions
    void Register(MRegistries& Registries) override
    {
        FAssetTypeDesc Effect;
        Effect.Icon = EUIIcon::Star;
        Effect.Hue = EUIHue::Orange;
        Effect.Tone = EUITone::Accent;
        Effect.Order = 4;
        LDataAssetTypesLibrary::Register<FEffect>(Registries.GetRegistry<MAssetTypeRegistry>(), MoveTemp(Effect));
        SEffectsSubsystem::RegisterSubsystem(Registries.GetRegistry<MComponentRegistry>());
    }
};

IMPLEMENT_MODULE(MParticlesModule)
