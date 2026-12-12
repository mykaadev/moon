#include "Components/MComponentRegistry.h"
#include "FOutpostTypes.h"
#include "Modules/MModule.h"
#include "Modules/MRegistries.h"

// The Outpost game's module: registers its components, behaviors and settings structs
class MOutpostModule final : public MModule
{
public: // Functions
    void Register(MRegistries& Registries) override { FOutpostTypes::Register(Registries.GetRegistry<MComponentRegistry>()); }
};

IMPLEMENT_MODULE(MOutpostModule)
