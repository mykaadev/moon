#include "Components/MComponentRegistry.h"
#include "Debug/MDebugCategories.h"
#include "Modules/MModule.h"
#include "Modules/MRegistries.h"
#include "Rendering/Data/FRenderSettings.h"
#include "Rendering/Library/FRenderViews.h"
#include "Rendering/MRenderAssets.h"
#include "Settings/MSettings.h"

// The renderer, the GPU assets and the scene drawing: the session's render assets, the views and the renderer's settings
class MRenderingModule final : public MModule
{
public: // Functions
    void Register(MRegistries& Registries) override
    {
        MRenderAssets::RegisterSubsystem(Registries.Get<MComponentRegistry>());
        FRenderViews::RegisterViews(Registries.Get<MDebugCategories>());
        static_cast<void>(Registries.Get<MSettings>().Register<FRenderSettings>({.Prefix = FString(FRenderSettings::Prefix), .Section = "Rendering"}));
    }
};

IMPLEMENT_MODULE(MRenderingModule)
