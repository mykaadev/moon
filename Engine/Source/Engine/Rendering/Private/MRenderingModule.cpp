#include "Core/Modules/Objects/MModule.h"
#include "Core/Modules/Objects/MRegistries.h"
#include "Core/Settings/Registries/MSettingRegistry.h"
#include "Rendering/Libraries/LRenderViewsLibrary.h"
#include "Rendering/Registries/MPostProcessRegistry.h"
#include "Rendering/Registries/MRenderViewRegistry.h"
#include "Rendering/Subsystems/SRenderAssetsSubsystem.h"
#include "Rendering/Types/FRenderSettings.h"
#include "World/Registries/MComponentRegistry.h"

// The renderer, GPU assets and scene drawing, with its views, overlays and settings
class MRenderingModule final : public MModule
{
public: // Functions
    void Register(MRegistries& Registries) override
    {
        SRenderAssetsSubsystem::RegisterSubsystem(Registries.GetRegistry<MComponentRegistry>());
        Registries.AddRegistry<MRenderViewRegistry>();
        Registries.AddRegistry<MPostProcessRegistry>();
        LRenderViewsLibrary::RegisterViews(Registries);
        static_cast<void>(Registries.GetRegistry<MSettingRegistry>().Register<FRenderSettings>());
    }
};

IMPLEMENT_MODULE(MRenderingModule)
