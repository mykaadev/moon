#include "Components/MComponentRegistry.h"
#include "Debug/MDebugCategories.h"
#include "Modules/MModule.h"
#include "Modules/MRegistries.h"
#include "Rendering/Library/FRenderViews.h"
#include "Rendering/MRenderAssets.h"

// The renderer, the GPU assets and the scene drawing: the session's render assets and the views
class MRenderingModule final : public MModule
{
public: // Functions
    void Register(MRegistries& Registries) override
    {
        MRenderAssets::RegisterSubsystem(Registries.Get<MComponentRegistry>());
        FRenderViews::RegisterViews(Registries.Get<MDebugCategories>());
    }
};

IMPLEMENT_MODULE(MRenderingModule)
