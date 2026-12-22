#include "Commands/FSandboxCommands.h"
#include "Commands/MCommands.h"
#include "Components/MComponentRegistry.h"
#include "Data/FSandboxItem.h"
#include "GameUI/MWidgetTypes.h"
#include "Modules/MKindRegistry.h"
#include "Modules/MModule.h"
#include "Modules/MRegistries.h"
#include "PostProcesses/DepthCheckTypes.h"
#include "PostProcesses/Library/FDepthCheck.h"
#include "Rendering/MPostProcesses.h"
#include "Widgets/MSandboxDial.h"

// The Sandbox game's module: registers its data, widget, commands and post processes; its behaviors register themselves
class MSandboxModule final : public MModule
{
public: // Functions
    void Register(MRegistries& Registries) override
    {
        MComponentRegistry& Types = Registries.GetRegistry<MComponentRegistry>();
        Types.RegisterStruct<FSandboxItem>();
        Types.Register<FDepthCheckComponent>();
        MKindRegistry& Kinds = Registries.GetRegistry<MKindRegistry>();
        Kinds.Register<FSandboxItemEffect, FSandboxHealEffect>("Heal");
        Kinds.Register<FSandboxItemEffect, FSandboxWarmEffect>("Warm");
        Kinds.Register<FSandboxItemEffect, FSandboxSoundEffect>("PlaySound");
        Kinds.Register<FSandboxItemEffect, FSandboxTurnEffect>("InTurn");
        Registries.GetRegistry<MWidgetTypes>().Register<MSandboxDial>();
        FSandboxCommands::Register(Registries.GetRegistry<MCommands>());
        FDepthCheck::Register(Registries.GetRegistry<MPostProcesses>());
    }
};

IMPLEMENT_MODULE(MSandboxModule)
