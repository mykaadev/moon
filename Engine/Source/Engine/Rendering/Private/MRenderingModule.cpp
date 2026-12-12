#include "Components/MComponentRegistry.h"
#include "Modules/MModule.h"
#include "Modules/MRegistries.h"
#include "Rendering/Library/FRenderViews.h"
#include "Rendering/MRenderAssets.h"

// The renderer, the GPU assets and the scene drawing: the session's render assets, the view modes and the overlays
class MRenderingModule final : public MModule
{
public: // Functions
    void Register(MRegistries& Registries) override
    {
        MRenderAssets::RegisterSubsystem(Registries.Get<MComponentRegistry>());
        FRenderViews::RegisterViews(Registries);
    }
};

IMPLEMENT_MODULE(MRenderingModule)
