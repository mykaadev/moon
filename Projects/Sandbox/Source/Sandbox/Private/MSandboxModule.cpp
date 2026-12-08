#include "Behaviors/MCameraPath.h"
#include "Behaviors/MCellSwitch.h"
#include "Behaviors/MStressGrid.h"
#include "Components/MComponentRegistry.h"
#include "Modules/MModule.h"

// The Sandbox game's module: registers its behaviors
class MSandboxModule final : public MModule
{
public: // Functions
    void RegisterTypes(MComponentRegistry& Types) override
    {
        Types.Register<MCameraPath>();
        Types.Register<MCellSwitch>();
        Types.Register<MStressGrid>();
    }
};

IMPLEMENT_MODULE(MSandboxModule)
