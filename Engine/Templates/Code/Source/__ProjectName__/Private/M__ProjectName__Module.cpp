#include "Core/Modules/Objects/MModule.h"
#include "Core/Modules/Objects/MRegistries.h"

// The game's module; its components and behaviors register themselves, subsystems and settings go here
class M{{ProjectName}}Module final : public MModule
{
public: // Functions
    void Register(MRegistries& /*Registries*/) override
    {
    }
};

IMPLEMENT_MODULE(M{{ProjectName}}Module)
