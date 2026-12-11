#include "Components/MComponentRegistry.h"
#include "Modules/MModule.h"
#include "Modules/MRegistries.h"
#include "Rendering/MRenderAssets.h"

// The renderer, the GPU assets and the scene drawing: the session's render assets
class MRenderingModule final : public MModule
{
public: // Functions
    void Register(MRegistries& Registries) override
    {
        MRenderAssets::RegisterSubsystem(Registries.Get<MComponentRegistry>());
    }
};

IMPLEMENT_MODULE(MRenderingModule)
