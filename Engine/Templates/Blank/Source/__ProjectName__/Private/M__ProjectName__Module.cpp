#include "Components/MComponentRegistry.h"
#include "Modules/MModule.h"

// The game's module: registers its components and behaviors, so the editor can add, show and save them
class M{{ProjectName}}Module final : public MModule
{
public: // Functions
    void RegisterTypes(MComponentRegistry& /*Types*/) override
    {
        // Types.Register<MDrift>();
    }
};

IMPLEMENT_MODULE(M{{ProjectName}}Module)
