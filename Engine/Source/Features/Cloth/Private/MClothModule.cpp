#include "Cloth/Subsystems/SClothsSubsystem.h"
#include "Core/Modules/Objects/MModule.h"
#include "Core/Modules/Objects/MRegistries.h"
#include "World/Registries/MComponentRegistry.h"

// Flags, curtains and capes: the subsystem that moves them; their component registers itself
class MClothModule final : public MModule
{
public: // Functions
    void Register(MRegistries& Registries) override { SClothsSubsystem::RegisterSubsystem(Registries.GetRegistry<MComponentRegistry>()); }
};

IMPLEMENT_MODULE(MClothModule)
