#include "Components/MComponentRegistry.h"
#include "Modules/MModule.h"
#include "Modules/MRegistries.h"
#include "Rendering/Data/FRenderSettings.h"
#include "Rendering/Library/FRenderViews.h"
#include "Rendering/MRenderAssets.h"
#include "Rendering/MRenderViews.h"
#include "Settings/MSettings.h"

// The renderer, the GPU assets and the scene drawing: the session's render assets, the view modes, the overlays and
// the renderer's settings
class MRenderingModule final : public MModule
{
public: // Functions
    void Register(MRegistries& Registries) override
    {
        MRenderAssets::RegisterSubsystem(Registries.GetRegistry<MComponentRegistry>());
        Registries.AddRegistry<MRenderViews>();
        FRenderViews::RegisterViews(Registries);
        static_cast<void>(Registries.GetRegistry<MSettings>().Register<FRenderSettings>({.Prefix = FString(FRenderSettings::Prefix), .Section = "Rendering"}));
    }
};

IMPLEMENT_MODULE(MRenderingModule)
