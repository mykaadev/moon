#include "Behaviors/MCellSwitch.h"
#include "Components/MComponentRegistry.h"
#include "Modules/MModule.h"

// The Sandbox game's module: registers its behaviors
class MSandboxModule final : public MModule
{
public: // Functions
    void RegisterTypes(MComponentRegistry& Types) override
    {
        Types.Register<MCellSwitch>();
    }
};

IMPLEMENT_MODULE(MSandboxModule)
