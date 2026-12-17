#include "Components/MComponentRegistry.h"
#include "Modules/MModule.h"
#include "Modules/MRegistries.h"

// The game's module: registers its components and behaviors for the editor
class M{{ProjectName}}Module final : public MModule
{
public: // Functions
    void Register(MRegistries& /*Registries*/) override
    {
        // Registries.GetRegistry<MComponentRegistry>().Register<MDrift>();
    }
};

IMPLEMENT_MODULE(M{{ProjectName}}Module)
