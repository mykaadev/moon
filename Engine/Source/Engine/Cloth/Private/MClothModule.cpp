#include "Cloth/MCloths.h"
#include "Components/MComponentRegistry.h"
#include "Modules/MModule.h"
#include "Modules/MRegistries.h"

// Flags, curtains and capes: the subsystem that moves them; their component registers itself
class MClothModule final : public MModule
{
public: // Functions
    void Register(MRegistries& Registries) override { MCloths::RegisterSubsystem(Registries.GetRegistry<MComponentRegistry>()); }
};

IMPLEMENT_MODULE(MClothModule)
