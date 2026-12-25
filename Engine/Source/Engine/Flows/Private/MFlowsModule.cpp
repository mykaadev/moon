#include "Components/MComponentRegistry.h"
#include "Developer/MFlowsTool.h"
#include "Flows/Data/FFlowSettings.h"
#include "Flows/Library/FFlows.h"
#include "Flows/MFlows.h"
#include "Modules/MModule.h"
#include "Modules/MRegistries.h"

// Flows: steps that run one after the other, and the subsystem that runs them
class MFlowsModule final : public MModule
{
public: // Functions
    void Register(MRegistries& Registries) override
    {
        FAssetTypeDesc Flow;
        Flow.Icon = EUIIcon::SkipForward;
        Flow.Hue = EUIHue::Amber;
        Flow.Tone = EUITone::Accent;
        Flow.Order = 3;
        FFlows::Register<FFlow>(Registries, MoveTemp(Flow));
        MComponentRegistry& Components = Registries.GetRegistry<MComponentRegistry>();
        Components.RegisterSceneSettings<FFlowSettings>();
        MFlows::RegisterSubsystem(Components);
        MFlowsTool::RegisterSubsystem(Components);
    }
};

IMPLEMENT_MODULE(MFlowsModule)
