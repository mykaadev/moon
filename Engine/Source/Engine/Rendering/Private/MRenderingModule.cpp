#include "Components/MComponentRegistry.h"
#include "Modules/MModule.h"
#include "Modules/MRegistries.h"
#include "Rendering/Data/FRenderSettings.h"
#include "Rendering/Library/FRenderViews.h"
#include "Rendering/MPostProcesses.h"
#include "Rendering/MRenderAssets.h"
#include "Rendering/MRenderViews.h"
#include "Settings/MSettings.h"

// The renderer, GPU assets and scene drawing, with its views, overlays and settings
class MRenderingModule final : public MModule
{
public: // Functions
    void Register(MRegistries& Registries) override
    {
        MRenderAssets::RegisterSubsystem(Registries.GetRegistry<MComponentRegistry>());
        Registries.AddRegistry<MRenderViews>();
        Registries.AddRegistry<MPostProcesses>();
        FRenderViews::RegisterViews(Registries);
        static_cast<void>(Registries.GetRegistry<MSettings>().Register<FRenderSettings>());
    }
};

IMPLEMENT_MODULE(MRenderingModule)
