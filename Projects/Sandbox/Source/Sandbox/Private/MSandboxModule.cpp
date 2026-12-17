#include "Behaviors/MCameraPath.h"
#include "Behaviors/MCellSwitch.h"
#include "Behaviors/MNameTagLoad.h"
#include "Behaviors/MSoundSwarm.h"
#include "Behaviors/MStressGrid.h"
#include "Behaviors/MViewTour.h"
#include "Commands/FSandboxCommands.h"
#include "Commands/MCommands.h"
#include "Components/MComponentRegistry.h"
#include "Data/FSandboxItem.h"
#include "Modules/MModule.h"
#include "Modules/MRegistries.h"

// The Sandbox game's module: registers its behaviors and its commands
class MSandboxModule final : public MModule
{
public: // Functions
    void Register(MRegistries& Registries) override
    {
        MComponentRegistry& Types = Registries.GetRegistry<MComponentRegistry>();
        Types.Register<MCameraPath>();
        Types.Register<MCellSwitch>();
        Types.Register<MNameTagLoad>();
        Types.Register<MSoundSwarm>();
        Types.Register<MStressGrid>();
        Types.Register<MViewTour>();
        Types.RegisterStruct<FSandboxItem>();
        FSandboxCommands::Register(Registries.GetRegistry<MCommands>());
    }
};

IMPLEMENT_MODULE(MSandboxModule)
