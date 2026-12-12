#include "Components/MComponentRegistry.h"
#include "FMoonMinerTypes.h"
#include "Modules/MModule.h"
#include "Modules/MRegistries.h"

// The Moon Miner game's module: registers its components, behaviors and settings structs
class MMoonMinerModule final : public MModule
{
public: // Functions
    void Register(MRegistries& Registries) override { FMoonMinerTypes::Register(Registries.GetRegistry<MComponentRegistry>()); }
};

IMPLEMENT_MODULE(MMoonMinerModule)
