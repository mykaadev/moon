#include "Core/Commands/Registries/MCommandRegistry.h"
#include "Core/Modules/Objects/MModule.h"
#include "Core/Modules/Objects/MRegistries.h"
#include "Flows/Libraries/LFlowsLibrary.h"
#include "GameUI/Registries/MWidgetTypeRegistry.h"
#include "Rendering/Registries/MPostProcessRegistry.h"
#include "Sandbox/Commands/Libraries/LSandboxCommandsLibrary.h"
#include "Sandbox/PostProcesses/Libraries/LDepthCheckLibrary.h"
#include "Sandbox/PostProcesses/Types/DepthCheckTypes.h"
#include "Sandbox/Types/FSandboxItem.h"
#include "Sandbox/Types/SandboxSkillTree.h"
#include "Sandbox/Types/SandboxTalk.h"
#include "Sandbox/Widgets/WSandboxDialWidget.h"
#include "World/Graphs/Libraries/LGraphKindsLibrary.h"
#include "World/Registries/MComponentRegistry.h"

// The Sandbox game's module: registers its data, widget, commands and post processes; its behaviors register themselves
class MSandboxModule final : public MModule
{
public: // Functions
    void Register(MRegistries& Registries) override
    {
        MComponentRegistry& Types = Registries.GetRegistry<MComponentRegistry>();
        Types.RegisterStruct<FSandboxItem>();
        Types.Register<CDepthCheckComponent>();
        FAssetTypeDesc SkillTree;
        SkillTree.Icon = EUIIcon::Layers;
        SkillTree.Hue = EUIHue::Violet;
        LGraphKindsLibrary::Register<FSandboxSkillTree>(Registries, MoveTemp(SkillTree));
        FAssetTypeDesc Talk;
        Talk.Icon = EUIIcon::BookOpen;
        Talk.Hue = EUIHue::Pink;
        LFlowsLibrary::Register<FSandboxTalk>(Registries, MoveTemp(Talk));
        Registries.GetRegistry<MWidgetTypeRegistry>().Register<WSandboxDialWidget>();
        LSandboxCommandsLibrary::Register(Registries.GetRegistry<MCommandRegistry>());
        LDepthCheckLibrary::Register(Registries.GetRegistry<MPostProcessRegistry>());
    }
};

IMPLEMENT_MODULE(MSandboxModule)
