#include "Components/MComponentRegistry.h"
#include "Modules/FModuleContext.h"
#include "Modules/MModule.h"
#include "Modules/MRegistries.h"
#include "Terrain/MScatter.h"
#include "Terrain/MTerrain.h"

// The height-map terrain and the scatter that places meshes on it: their components and subsystems
class MTerrainModule final : public MModule
{
public: // Functions
    void Register(MRegistries& Registries) override
    {
        MComponentRegistry& Types = Registries.Get<MComponentRegistry>();
        MTerrain::RegisterComponents(Types);
        MScatter::RegisterComponents(Types);
        MTerrain::RegisterSubsystem(Types);
        MScatter::RegisterSubsystem(Types);
    }

    void Startup(const FModuleContext& Context) override
    {
        if (Context.Debug != nullptr)
        {
            MTerrain::AddCategories(*Context.Debug);
        }
        MScatter::RegisterSettings(Context.Settings);
    }
};

IMPLEMENT_MODULE(MTerrainModule)
