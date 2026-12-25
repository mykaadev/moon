#include "Commands/FSandboxCommands.h"
#include "Commands/MCommands.h"
#include "Components/MComponentRegistry.h"
#include "Data/FSandboxItem.h"
#include "Data/SandboxSkillTree.h"
#include "Data/SandboxTalk.h"
#include "Flows/Library/FFlows.h"
#include "GameUI/MWidgetTypes.h"
#include "Graphs/Library/FGraphKinds.h"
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
        FAssetTypeDesc SkillTree;
        SkillTree.Icon = EUIIcon::Layers;
        SkillTree.Hue = EUIHue::Violet;
        FGraphKinds::Register<FSandboxSkillTree>(Registries, MoveTemp(SkillTree));
        FAssetTypeDesc Talk;
        Talk.Icon = EUIIcon::BookOpen;
        Talk.Hue = EUIHue::Pink;
        FFlows::Register<FSandboxTalk>(Registries, MoveTemp(Talk));
        Registries.GetRegistry<MWidgetTypes>().Register<MSandboxDial>();
        FSandboxCommands::Register(Registries.GetRegistry<MCommands>());
        FDepthCheck::Register(Registries.GetRegistry<MPostProcesses>());
    }
};

IMPLEMENT_MODULE(MSandboxModule)
