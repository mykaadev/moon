#include "Core/Modules/Objects/MModule.h"
#include "Core/Modules/Objects/MRegistries.h"
#include "Flows/Libraries/LFlowsLibrary.h"
#include "Flows/Subsystems/SFlowsSubsystem.h"
#include "Flows/Subsystems/SFlowsToolSubsystem.h"
#include "Flows/Types/FFlowSettings.h"
#include "World/Registries/MComponentRegistry.h"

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
        LFlowsLibrary::Register<FFlow>(Registries, MoveTemp(Flow));
        MComponentRegistry& Components = Registries.GetRegistry<MComponentRegistry>();
        Components.RegisterSceneSettings<FFlowSettings>();
        SFlowsSubsystem::RegisterSubsystem(Components);
        SFlowsToolSubsystem::RegisterSubsystem(Components);
    }
};

IMPLEMENT_MODULE(MFlowsModule)
