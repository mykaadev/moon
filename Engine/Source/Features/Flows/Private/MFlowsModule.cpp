#include "Core/Modules/Objects/MModule.h"
#include "Core/Modules/Objects/MRegistries.h"
#include "Flows/Libraries/LFlowsLibrary.h"
#include "Flows/Types/FFlowSettings.h"
#include "World/Registries/MComponentRegistry.h"

// Flows: steps that run one after the other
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
        LFlowsLibrary::Register<FFlow>(Registries, MoveTemp(Flow));
        Registries.GetRegistry<MComponentRegistry>().RegisterSceneSettings<FFlowSettings>();
    }
};

IMPLEMENT_MODULE(MFlowsModule)
