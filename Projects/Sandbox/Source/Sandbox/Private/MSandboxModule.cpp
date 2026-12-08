#include "Behaviors/MCameraPath.h"
#include "Behaviors/MCellSwitch.h"
#include "Behaviors/MNameTagLoad.h"
#include "Behaviors/MSoundSwarm.h"
#include "Behaviors/MStressGrid.h"
#include "Behaviors/MViewTour.h"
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
        Types.Register<MNameTagLoad>();
        Types.Register<MSoundSwarm>();
        Types.Register<MStressGrid>();
        Types.Register<MViewTour>();
    }
};

IMPLEMENT_MODULE(MSandboxModule)
