#include "Commands/FSandboxCommands.h"
#include "Commands/MCommands.h"
#include "Components/MComponentRegistry.h"
#include "Data/FSandboxItem.h"
#include "GameUI/MWidgetTypes.h"
#include "Modules/MModule.h"
#include "Modules/MRegistries.h"
#include "Widgets/MSandboxDial.h"

// The Sandbox game's module: registers its data, widget and commands; its behaviors register themselves
class MSandboxModule final : public MModule
{
public: // Functions
    void Register(MRegistries& Registries) override
    {
        MComponentRegistry& Types = Registries.GetRegistry<MComponentRegistry>();
        Types.RegisterStruct<FSandboxItem>();
        Registries.GetRegistry<MWidgetTypes>().Register<MSandboxDial>();
        FSandboxCommands::Register(Registries.GetRegistry<MCommands>());
    }
};

IMPLEMENT_MODULE(MSandboxModule)
